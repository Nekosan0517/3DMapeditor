#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');

const MAX_READ_LINES = 150;
const REQUIRE_BOUNDS_OVER_LINES = 80;
const MAX_SRC_FILE_LINES = 400;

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

function isForbiddenDirRel(rel) {
  return rel !== null && /^(build|packages|vcpkg_installed|\.vs|\.git)(?:\/|$)/i.test(rel);
}

function isGeneratedIndexRel(rel) {
  return rel !== null && (/^docs\/SYMBOL_INDEX\.md$/i.test(rel) || /^docs\/index\/[^/]+\.md$/i.test(rel));
}

function splitCommandSegments(cmd) {
  const segments = [];
  let cur = '';
  let quote = null;
  for (let i = 0; i < cmd.length; i++) {
    const ch = cmd[i];
    if (quote) {
      cur += ch;
      if (ch === quote && cmd[i - 1] !== '\\' && cmd[i - 1] !== '`') {
        quote = null;
      }
      continue;
    }
    if (ch === '"' || ch === "'") {
      quote = ch;
      cur += ch;
      continue;
    }
    const two = cmd.slice(i, i + 2);
    if (two === '&&' || two === '||') {
      if (cur.trim()) segments.push(cur.trim());
      cur = '';
      i++;
      continue;
    }
    if (ch === ';' || ch === '|' || ch === '\r' || ch === '\n') {
      if (cur.trim()) segments.push(cur.trim());
      cur = '';
      continue;
    }
    cur += ch;
  }
  if (cur.trim()) segments.push(cur.trim());
  return segments;
}

function hasForbiddenDirToken(seg) {
  return /(?:^|[\s'"\\\/=:])(build|packages|vcpkg_installed|\.vs|\.git)(?:$|[\s'"\\\/])/i.test(seg);
}

function isSafeSearchScope(seg, wsRoot) {
  if (hasForbiddenDirToken(seg)) return false;

  const pathArgMatch = seg.match(/(?:-Path|-LiteralPath)\s+([^\r\n]+)/i);
  const targetText = pathArgMatch ? pathArgMatch[1] : seg;

  // PowerShell variable target (e.g. $tp, $env:..., $PSScriptRoot) - allow unless it names forbidden dirs
  if (/^\s*["']?\$[A-Za-z_]/i.test(targetText.trim())) {
    return true;
  }

  const absMatches = targetText.match(/[A-Za-z]:[\\/][^\s'"`,;)]+/g);
  if (absMatches && absMatches.length > 0) {
    return absMatches.every((p) => {
      const rel = getRelativeToWorkspace(p, wsRoot);
      if (rel === null) return true; // outside workspace
      return /^(src|docs|scripts|\.agents|\.vscode)(?:\/|$)/i.test(rel);
    });
  }

  return /(?:^|[\s'"=,])(?:\.[\\/])?(src|docs|scripts|\.agents|\.vscode)(?:$|[\s'"\\\/,])/i.test(targetText);
}

function targetsSrcInShell(seg) {
  return /(?:^|[\s'"=,(\\[\/])(?:\.[\\/])?src(?:[\\/]|$)/i.test(seg);
}

function handleRunCommand(args, wsRoot) {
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

    // Rule B: Block shell file-reading commands targeting src/ (bypass prevention)
    const isShellFileRead =
      /\b(Get-Content|gc|cat|type|more|head|tail)\b/i.test(seg) ||
      /\[System\.IO\.File\]::ReadAll(?:Lines|Text)/i.test(seg);
    if (isShellFileRead && targetsSrcInShell(seg)) {
      deny('Reading src/ via shell commands is blocked. Locate line numbers in docs/SYMBOL_INDEX.md (or docs/index/*.md) and use read_file with StartLine/EndLine.');
    }

    // Rule C: Block direct build/VCS tools (use wrappers)
    if (/^(?:&\s*)?['"]?(cmake|msbuild|cl|ninja|vcpkg)(?:\.exe)?['"]?(?:\s|$)/i.test(seg)) {
      deny("Direct build tool invocation is blocked. Use .\\scripts\\verify.ps1 instead.");
    }
    if (/^(?:&\s*)?['"]?git(?:\.exe)?['"]?(?:\s|$)/i.test(seg)) {
      deny("Bare 'git' is not in PATH. Use .\\scripts\\git.cmd <args> instead.");
    }
  }

  allow();
}

function handleReadFile(args, wsRoot) {
  const filePath = String(args.Path || '');
  const rel = getRelativeToWorkspace(filePath, wsRoot);

  // Rule D: Block reading build/, packages/, vcpkg_installed/, .vs/, .git/, or runtime logs/ini
  if (isForbiddenDirRel(rel)) {
    deny(`Reading inside ${rel.split('/')[0]}/ is blocked to save tokens.`);
  }
  if (rel !== null && /^(Log\.txt|imgui\.ini)$/i.test(rel)) {
    deny(`Reading ${rel} is blocked to save tokens.`);
  }

  // Rule E: Enforce bounded StartLine & EndLine (<= 150 lines) when reading src/ files (> 80 lines)
  const isSrcFile = rel !== null && /^src\//i.test(rel);
  if (isSrcFile) {
    const hasStart = args.StartLine != null;
    const hasEnd = args.EndLine != null;
    const span = (hasStart && hasEnd) ? (Number(args.EndLine) - Number(args.StartLine) + 1) : Infinity;

    if (hasStart && hasEnd && span > MAX_READ_LINES) {
      deny(`read_file span for src/ is ${span} lines (> ${MAX_READ_LINES}). Narrow StartLine/EndLine using docs/SYMBOL_INDEX.md or docs/index/*.md.`);
    }

    if (!hasStart || !hasEnd) {
      try {
        if (fs.existsSync(filePath)) {
          const content = fs.readFileSync(filePath, 'utf8');
          const lineCount = content.split(/\r?\n/).length;
          if (lineCount > REQUIRE_BOUNDS_OVER_LINES) {
            const base = path.basename(filePath);
            deny(`${base} has ${lineCount} lines (> ${REQUIRE_BOUNDS_OVER_LINES}). First locate Lxx in docs/SYMBOL_INDEX.md (or docs/index/*.md) and pass StartLine & EndLine (<= ${MAX_READ_LINES} lines).`);
          }
        }
      } catch {
        // Fail open on read error
      }
    }
  }

  allow();
}

function countLines(text) {
  if (!text) return 0;
  return String(text).split(/\r?\n/).length;
}

function handleWriteOrEdit(name, args, wsRoot) {
  const filePath = String(args.Path || '');
  const rel = getRelativeToWorkspace(filePath, wsRoot);

  // Rule F: Protect generated/build directories and auto-generated index files
  if (isForbiddenDirRel(rel)) {
    deny(`Writing inside ${rel.split('/')[0]}/ is blocked.`);
  }
  if (isGeneratedIndexRel(rel)) {
    deny(`Manual edits to ${rel} are blocked. Run .\\scripts\\generate_index.ps1 or .\\scripts\\verify.ps1 -FixIndex instead.`);
  }

  // Rule G: Prevent src/ files from exceeding MAX_SRC_FILE_LINES (400)
  const isSrcCode = rel !== null && /^src\/.*\.(h|hpp|cpp|c)$/i.test(rel);
  if (isSrcCode) {
    if (name === 'write_file') {
      const nextLines = countLines(args.Content || '');
      if (args.Append) {
        try {
          const curLines = fs.existsSync(filePath) ? countLines(fs.readFileSync(filePath, 'utf8')) : 0;
          if (curLines + nextLines > MAX_SRC_FILE_LINES) {
            deny(`Appending would push ${rel} to ${curLines + nextLines} lines (> ${MAX_SRC_FILE_LINES}). Split responsibilities into a new file.`);
          }
        } catch {}
      } else if (nextLines > MAX_SRC_FILE_LINES) {
        deny(`write_file would create ${rel} with ${nextLines} lines (> ${MAX_SRC_FILE_LINES}). Split responsibilities to stay <= ${MAX_SRC_FILE_LINES} lines.`);
      }
    } else if (name === 'edit_file') {
      try {
        if (fs.existsSync(filePath)) {
          const curLines = countLines(fs.readFileSync(filePath, 'utf8'));
          const delta = countLines(args.Replacement || '') - countLines(args.Target || '');
          const estLines = curLines + delta;
          if (delta > 0 && estLines > MAX_SRC_FILE_LINES) {
            deny(`Edit would grow ${rel} to ~${estLines} lines (> ${MAX_SRC_FILE_LINES}). Split responsibilities before adding more code.`);
          }
        }
      } catch {}
    }
  }

  allow();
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

if (name === 'run_command') handleRunCommand(args, wsRoot);
if (name === 'read_file') handleReadFile(args, wsRoot);
if (name === 'write_file' || name === 'edit_file') handleWriteOrEdit(name, args, wsRoot);

allow();
