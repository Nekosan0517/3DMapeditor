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

const name = toolCall.name;
const args = toolCall.args || {};

if (name === 'run_command') {
  const cmd = String(args.CommandLine || '').trim();

  // Rule A: Block blind recursive scans of workspace root
  const hasRecurse = /\b(Get-ChildItem|gci)\b[^\r\n]*-Recurse\b/i.test(cmd) || /\bdir\s+\/s\b/i.test(cmd);
  if (hasRecurse) {
    const hasSafeScope = /(-Path\s+)?['"]?(\.\\)?(src|docs|scripts|\.agents|\.vscode)\b/i.test(cmd)
      || /[A-Za-z]:\\(?!Users\\nekos\\source\\repos\\3DMapeditor['"]?(\s|$))/i.test(cmd);
    if (!hasSafeScope) {
      deny('Blocked blind recursive scan of workspace root (would hit build/, packages/, vcpkg_installed/). Check docs/INDEX.md first, or scope -Path to src/, docs/, or scripts/.');
    }
  }

  // Rule B: Block bare `cmake` (not in PATH; use scripts/verify.ps1)
  if (/(^|[;&|]\s*)cmake(\s|$)/i.test(cmd) && !/verify\.ps1/i.test(cmd)) {
    deny("Bare 'cmake' is not in PATH. Use .\\scripts\\verify.ps1 (with -Configure / -FixIndex as needed) instead.");
  }

  // Rule C: Block bare `git` (not in PATH; use scripts/git.ps1)
  if (/(^|[;&|]\s*)git\s+/i.test(cmd) && !/git\.ps1/i.test(cmd)) {
    deny("Bare 'git' is not in PATH. Use .\\scripts\\git.ps1 <args> instead.");
  }

  allow();
}

if (name === 'read_file') {
  const filePath = String(args.Path || '');
  const norm = filePath.replace(/[\\/]+/g, '/');

  // Rule D: Block reading huge third-party / generated directories
  if (/\/3DMapeditor\/(packages|vcpkg_installed|\.vs|build\/vcpkg_installed)\//i.test(norm)) {
    deny('Reading inside packages/, vcpkg_installed/, or .vs/ is blocked to save tokens.');
  }

  // Rule E: Require StartLine/EndLine when reading large src/ files (> 400 lines)
  const isSrcFile = /\/3DMapeditor\/src\//i.test(norm);
  const hasRange = args.StartLine != null || args.EndLine != null;
  if (isSrcFile && !hasRange) {
    try {
      if (fs.existsSync(filePath)) {
        const content = fs.readFileSync(filePath, 'utf8');
        const lineCount = content.split(/\r?\n/).length;
        if (lineCount > 400) {
          const base = path.basename(filePath);
          deny(`${base} has ${lineCount} lines (> 400). Check docs/SYMBOL_INDEX.md and pass StartLine/EndLine to read_file.`);
        }
      }
    } catch {
      // Fail open on read error
    }
  }

  allow();
}

allow();
