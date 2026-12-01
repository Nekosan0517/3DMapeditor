#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');

function respond(obj) {
  process.stdout.write(JSON.stringify(obj) + '\n');
  process.exit(0);
}

function allow() {
  respond({ decision: 'allow' });
}

function deny(reason) {
  respond({ decision: 'deny', reason });
}

function normPosix(p) {
  return String(p || '').replace(/[\\/]+/g, '/').replace(/\/+$/, '');
}

function getWorkspaceRoot(payload) {
  const fromPaths = Array.isArray(payload && payload.workspacePaths) && payload.workspacePaths[0];
  const raw = fromPaths || (payload && payload.cwd) || path.resolve(__dirname, '..', '..');
  return normPosix(raw);
}

function getRelativeToWorkspace(filePath, wsRoot) {
  const normFile = normPosix(filePath);
  const lowerFile = normFile.toLowerCase();
  const lowerRoot = wsRoot.toLowerCase();
  if (lowerFile === lowerRoot) return '';
  if (lowerFile.startsWith(lowerRoot + '/')) {
    return normFile.slice(wsRoot.length + 1);
  }
  return null;
}

function splitCommandSegments(cmd) {
  return cmd.split(/(?:&&|\|\||[;|\r\n])+/g).map((s) => s.trim()).filter(Boolean);
}

function hasForbiddenDirToken(seg) {
  return /(?:^|[\s'"\\\/=:])(build|packages|vcpkg_installed|\.vs)(?:$|[\s'"\\\/])/i.test(seg);
}

function isSafeSearchScope(seg, wsRoot) {
  if (hasForbiddenDirToken(seg)) return false;

  // Check explicit -Path / -LiteralPath argument first
  const pathArgMatch = seg.match(/(?:-Path|-LiteralPath)\s+([^\r\n]+)/i);
  const targetText = pathArgMatch ? pathArgMatch[1] : seg;

  // Check absolute paths inside or outside workspace
  const absMatches = targetText.match(/[A-Za-z]:[\\/][^\s'"`,;)]+/g);
  if (absMatches && absMatches.length > 0) {
    return absMatches.every((p) => {
      const rel = getRelativeToWorkspace(p, wsRoot);
      if (rel === null) return true; // outside workspace
      return /^(src|docs|scripts|\.agents|\.vscode)(?:\/|$)/i.test(rel);
    });
  }

  // Require explicit safe relative path token (not just a pattern string after pipe)
  return /(?:^|[\s'"=,])(?:\.[\\/])?(src|docs|scripts|\.agents|\.vscode)(?:$|[\s'"\\\/,])/i.test(targetText);
}

let raw = '';
try {
  raw = fs.readFileSync(0, 'utf8');
} catch {
  allow();
}

let payload;
try {
  payload = JSON.parse(raw);
} catch {
  allow();
}

const toolCall = payload && payload.toolCall;
if (!toolCall || !toolCall.name) {
  allow();
}

const wsRoot = getWorkspaceRoot(payload);
const name = toolCall.name;
const args = toolCall.args || {};

if (name === 'run_command') {
  const cmd = String(args.CommandLine || '').trim();
  const segments = splitCommandSegments(cmd);

  for (const seg of segments) {
    // Rule A: Block blind recursive / forbidden-dir scans
    const isGciRecurse = /\b(Get-ChildItem|gci|ls|dir)\b/i.test(seg) && (/(?:^|\s)-(?:r|rec|recurse)\b/i.test(seg) || /\s\/s\b/i.test(seg));
    const isFindstrRecurse = /\bfindstr\b/i.test(seg) && /\s\/s\b/i.test(seg);
    const isSelectString = /\b(Select-String|sls)\b/i.test(seg) && /\s(?:-Path|-LiteralPath)\b/i.test(seg);
    const isGrepRecurse = /\b(rg|grep)\b/i.test(seg) && (/\brg\b/i.test(seg) || /\s-(?:r|R|-recursive)\b/.test(seg));

    if (isGciRecurse || isFindstrRecurse || isGrepRecurse) {
      if (!isSafeSearchScope(seg, wsRoot)) {
        deny('Blocked blind recursive scan (hits build/, packages/, vcpkg_installed/, .vs/). Check docs/INDEX.md or scope path to src/, docs/, or scripts/.');
      }
    } else if (isSelectString && !isSafeSearchScope(seg, wsRoot)) {
      deny('Blocked broad Select-String scan. Scope -Path to src/, docs/, or scripts/.');
    }

    // Rule B: Block bare `cmake` (not in PATH; use scripts/verify.ps1)
    if (/^(?:&\s*)?['"]?cmake(?:\.exe)?['"]?(?:\s|$)/i.test(seg)) {
      deny("Bare 'cmake' is not in PATH. Use .\\scripts\\verify.ps1 instead.");
    }

    // Rule C: Block bare `git` (not in PATH; use scripts/git.cmd)
    if (/^(?:&\s*)?['"]?git(?:\.exe)?['"]?(?:\s|$)/i.test(seg)) {
      deny("Bare 'git' is not in PATH. Use .\\scripts\\git.cmd <args> instead.");
    }
  }

  allow();
}

if (name === 'read_file') {
  const filePath = String(args.Path || '');
  const rel = getRelativeToWorkspace(filePath, wsRoot);

  // Rule D: Block reading build/, packages/, vcpkg_installed/, .vs/
  if (rel !== null && /^(build|packages|vcpkg_installed|\.vs)(?:\/|$)/i.test(rel)) {
    deny(`Reading inside ${rel.split('/')[0]}/ is blocked to save tokens.`);
  }

  // Rule E: Require bounded StartLine & EndLine (<= 400 lines) when reading large src/ files
  const isSrcFile = rel !== null && /^src\//i.test(rel);
  if (isSrcFile) {
    const hasStart = args.StartLine != null;
    const hasEnd = args.EndLine != null;
    const span = (hasStart && hasEnd) ? (Number(args.EndLine) - Number(args.StartLine) + 1) : Infinity;

    if (!hasStart || !hasEnd || span > 400) {
      try {
        if (fs.existsSync(filePath)) {
          const content = fs.readFileSync(filePath, 'utf8');
          const lineCount = content.split(/\r?\n/).length;
          if (lineCount > 400) {
            const base = path.basename(filePath);
            deny(`${base} has ${lineCount} lines (> 400). Check docs/SYMBOL_INDEX.md and pass both StartLine and EndLine (<= 400 lines).`);
          }
        }
      } catch {
        // Fail open on read error
      }
    }
  }

  allow();
}

allow();
