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
  return path.resolve(String(raw));
}

function resolveTargetPath(filePath, wsRoot) {
  const raw = String(filePath || '').trim();
  if (!raw) return '';
  if (/^[A-Za-z]:[\\/]/.test(raw) || /^\\\\/.test(raw) || raw.startsWith('/')) {
    return path.resolve(raw);
  }
  return path.resolve(wsRoot, raw);
}

function getRelativeToWorkspace(filePath, wsRoot) {
  const resolvedFile = resolveTargetPath(filePath, wsRoot);
  if (!resolvedFile) return null;
  const normFile = normPosix(resolvedFile);
  const normRoot = normPosix(wsRoot);
  const lowerFile = normFile.toLowerCase();
  const lowerRoot = normRoot.toLowerCase();
  if (lowerFile === lowerRoot) return '';
  if (lowerFile.startsWith(lowerRoot + '/')) {
    return normFile.slice(normRoot.length + 1);
  }
  return null;
}

function countLines(text) {
  if (text === undefined || text === null || text === '') return 0;
  const str = String(text);
  const withoutTrailingEol = str.replace(/\r?\n$/, '');
  if (withoutTrailingEol === '') return 1;
  return withoutTrailingEol.split(/\r?\n/).length;
}

function isForbiddenDirRel(rel) {
  return rel !== null && /^(x64|obj|build|packages|vcpkg_installed|\.vs|\.git)(?:\/|$)/i.test(rel);
}

function isForbiddenRuntimeFileRel(rel) {
  return rel !== null && /^(Log(?:\s*\(\d+\))?\.txt|imgui\.ini)$/i.test(rel);
}

function isGeneratedIndexRel(rel) {
  return rel !== null && (/^docs\/SYMBOL_INDEX\.md$/i.test(rel) || /^docs\/index\/[^/]+\.md$/i.test(rel));
}

function splitStatements(cmd) {
  const statements = [];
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
      if (cur.trim()) statements.push(cur.trim());
      cur = '';
      i++;
      continue;
    }
    if (ch === ';' || ch === '\r' || ch === '\n') {
      if (cur.trim()) statements.push(cur.trim());
      cur = '';
      continue;
    }
    cur += ch;
  }
  if (cur.trim()) statements.push(cur.trim());
  return statements;
}

function splitPipeline(stmt) {
  const stages = [];
  let cur = '';
  let quote = null;
  for (let i = 0; i < stmt.length; i++) {
    const ch = stmt[i];
    if (quote) {
      cur += ch;
      if (ch === quote && stmt[i - 1] !== '\\' && stmt[i - 1] !== '`') {
        quote = null;
      }
      continue;
    }
    if (ch === '"' || ch === "'") {
      quote = ch;
      cur += ch;
      continue;
    }
    if (ch === '|') {
      if (cur.trim()) stages.push(cur.trim());
      cur = '';
      continue;
    }
    cur += ch;
  }
  if (cur.trim()) stages.push(cur.trim());
  return stages;
}

function hasForbiddenDirToken(seg) {
  return /(?:^|[\s'"\\\/=:(,])(?:\.[\\/])?(x64|obj|build|packages|vcpkg_installed|\.vs|\.git)(?:$|[\s'"\\\/,)])/i.test(seg);
}

function hasForbiddenRuntimeToken(seg) {
  return /(?:^|[\s'"\\\/=:(,])(?:\.[\\/])?(Log(?:\s*\(\d+\))?\.txt|imgui\.ini)(?:$|[\s'"\\\/,)])/i.test(seg);
}

function targetsSrcInShell(seg) {
  return /(?:^|[\s'"=,(\\[\/])(?:\.[\\/])?src(?:[\\/]|$|[\s'",)])/i.test(seg);
}

function isShellFileRead(seg) {
  return (
    /\b(Get-Content|gc|cat|type|more|head|tail)\b/i.test(seg) ||
    /\[(?:System\.)?IO\.File\]::Read(?:AllLines|AllText|Lines|AllBytes)/i.test(seg) ||
    /\bSystem\.IO\.StreamReader\b/i.test(seg)
  );
}

function stripNonPathFlags(seg) {
  // Remove values passed to -Filter / -Include / -Exclude / -Pattern so they cannot spoof safe search scope
  return seg.replace(/(?:^|\s)-(?:Filter|Include|Exclude|Pattern|fi|inc|exc|pat)\s+(?:"[^"]*"|'[^']*'|[^\s]+)/gi, ' ');
}

function isSafeSearchScope(seg, wsRoot) {
  if (hasForbiddenDirToken(seg)) return false;

  const cleaned = stripNonPathFlags(seg);
  const pathArgMatch = cleaned.match(/(?:-Path|-LiteralPath)\s+((?:"[^"]*"|'[^']*'|[^-\r\n])+)/i);
  const targetText = (pathArgMatch ? pathArgMatch[1] : cleaned).trim();

  // PowerShell variable target (e.g. $tp, $env:..., $PSScriptRoot) - allow unless forbidden dir named
  if (/^["']?\$[A-Za-z_]/i.test(targetText)) {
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

function handleRunCommand(args, wsRoot) {
  const cmd = String(args.CommandLine || '').trim();
  const statements = splitStatements(cmd);

  for (const stmt of statements) {
    const stages = splitPipeline(stmt);
    let priorTargetsSrc = false;
    let priorTargetsForbidden = false;

    for (let idx = 0; idx < stages.length; idx++) {
      const seg = stages[idx];

      // Rule A: Block blind recursive / forbidden-dir scans
      const isGciRecurse =
        /\b(Get-ChildItem|gci|ls|dir)\b/i.test(seg) &&
        (/(?:^|\s)-(?:r|re|rec|recu|recur|recurs|recurse)\b/i.test(seg) || /\s\/s\b/i.test(seg));
      const isFindstrRecurse = /\bfindstr\b/i.test(seg) && /\s\/s\b/i.test(seg);
      const isGrepRecurse = /\b(rg|grep)\b/i.test(seg) && (/\brg\b/i.test(seg) || /\s-(?:r|R|-recursive)\b/.test(seg));
      const hasSls = /\b(Select-String|sls)\b/i.test(seg);
      const isSlsWithPathOrFirst = hasSls && (idx === 0 || /\s(?:-Path|-LiteralPath)\b/i.test(seg));

      if (isGciRecurse || isFindstrRecurse || isGrepRecurse) {
        if (!isSafeSearchScope(seg, wsRoot)) {
          deny('Blocked blind recursive scan (hits x64/, obj/, packages/, vcpkg_installed/, .vs/). Check docs/INDEX.md or scope path to src/, docs/, or scripts/.');
        }
      } else if (isSlsWithPathOrFirst && !isSafeSearchScope(seg, wsRoot)) {
        deny('Blocked broad Select-String scan. Scope path to src/, docs/, or scripts/.');
      }

      // Rule B: Block shell file-reading commands targeting src/ or forbidden dirs/logs (including via pipeline)
      const segTargetsSrc = targetsSrcInShell(seg);
      const segTargetsForbidden = hasForbiddenDirToken(seg) || hasForbiddenRuntimeToken(seg);

      if (isShellFileRead(seg)) {
        if (segTargetsSrc || priorTargetsSrc) {
          deny('Reading src/ via shell commands (including pipelines) is blocked. Locate line numbers in docs/index/*.md (or docs/SYMBOL_INDEX.md) and use read_file with StartLine/EndLine.');
        }
        if (segTargetsForbidden || priorTargetsForbidden) {
          deny('Reading x64/, obj/, build/, packages/, vcpkg_installed/, .vs/, .git/, or runtime logs via shell commands is blocked to save tokens.');
        }
      }

      if (segTargetsSrc) priorTargetsSrc = true;
      if (segTargetsForbidden) priorTargetsForbidden = true;

      // Rule C: Block direct build/VCS tools (use wrappers)
      if (/^(?:&\s*)?['"]?(cmake|msbuild|cl|ninja|vcpkg)(?:\.exe)?['"]?(?:\s|$)/i.test(seg)) {
        deny('Direct build tool invocation is blocked. Use .\\scripts\\verify.ps1 instead.');
      }
      if (/^(?:&\s*)?['"]?git(?:\.exe)?['"]?(?:\s|$)/i.test(seg)) {
        deny("Bare 'git' is not in PATH. Use .\\scripts\\git.cmd <args> instead.");
      }
    }
  }

  allow();
}

function handleReadFile(args, wsRoot) {
  const filePath = String(args.Path || '');
  const resolvedPath = resolveTargetPath(filePath, wsRoot);
  const rel = getRelativeToWorkspace(filePath, wsRoot);

  // Rule D: Block reading build/, packages/, vcpkg_installed/, .vs/, .git/, or runtime logs/ini
  if (isForbiddenDirRel(rel)) {
    deny(`Reading inside ${rel.split('/')[0]}/ is blocked to save tokens.`);
  }
  if (isForbiddenRuntimeFileRel(rel)) {
    deny(`Reading ${rel} is blocked to save tokens.`);
  }

  // Rule E: Enforce bounded StartLine & EndLine (<= 150 lines) when reading src/ files (> 80 lines)
  const isSrcFile = rel !== null && /^src\//i.test(rel);
  if (isSrcFile) {
    const hasStart = args.StartLine != null;
    const hasEnd = args.EndLine != null;
    const startNum = hasStart ? Number(args.StartLine) : NaN;
    const endNum = hasEnd ? Number(args.EndLine) : NaN;
    const validRange = hasStart && hasEnd && Number.isFinite(startNum) && Number.isFinite(endNum) && startNum >= 1 && endNum >= startNum;
    const span = validRange ? (endNum - startNum + 1) : Infinity;

    if (validRange && span > MAX_READ_LINES) {
      deny(`read_file span for src/ is ${span} lines (> ${MAX_READ_LINES}). Narrow StartLine/EndLine using docs/index/*.md or docs/SYMBOL_INDEX.md.`);
    }

    if (!validRange) {
      try {
        if (resolvedPath && fs.existsSync(resolvedPath)) {
          const content = fs.readFileSync(resolvedPath, 'utf8');
          const lineCount = countLines(content);
          if (lineCount > REQUIRE_BOUNDS_OVER_LINES) {
            const base = path.basename(resolvedPath);
            deny(`${base} has ${lineCount} lines (> ${REQUIRE_BOUNDS_OVER_LINES}). First locate Lxx in docs/index/*.md (or docs/SYMBOL_INDEX.md) and pass StartLine & EndLine (<= ${MAX_READ_LINES} lines).`);
          }
        }
      } catch {
        // Fail open on read error
      }
    }
  }

  allow();
}

function handleWriteOrEdit(name, args, wsRoot) {
  const filePath = String(args.Path || '');
  const resolvedPath = resolveTargetPath(filePath, wsRoot);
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
      const content = String(args.Content || '');
      if (args.Append) {
        try {
          const curText = (resolvedPath && fs.existsSync(resolvedPath)) ? fs.readFileSync(resolvedPath, 'utf8') : '';
          const nextLines = countLines(curText + content);
          if (nextLines > MAX_SRC_FILE_LINES) {
            deny(`Appending would push ${rel} to ${nextLines} lines (> ${MAX_SRC_FILE_LINES}). Split responsibilities into a new file.`);
          }
        } catch {}
      } else {
        const nextLines = countLines(content);
        if (nextLines > MAX_SRC_FILE_LINES) {
          deny(`write_file would create ${rel} with ${nextLines} lines (> ${MAX_SRC_FILE_LINES}). Split responsibilities to stay <= ${MAX_SRC_FILE_LINES} lines.`);
        }
      }
    } else if (name === 'edit_file') {
      try {
        if (resolvedPath && fs.existsSync(resolvedPath)) {
          const curText = fs.readFileSync(resolvedPath, 'utf8');
          const curLines = countLines(curText);
          const edits = Array.isArray(args.Edits) && args.Edits.length > 0
            ? args.Edits
            : [{ Target: args.Target, Replacement: args.Replacement }];
          let nextText = curText;
          let fallbackDelta = 0;
          for (const e of edits) {
            if (!e) continue;
            const target = String(e.Target || '');
            const replacement = String(e.Replacement || '');
            if (target.length > 0 && nextText.includes(target)) {
              nextText = nextText.split(target).join(replacement);
            } else {
              fallbackDelta += countLines(replacement) - countLines(target);
            }
          }
          const nextLines = countLines(nextText) + fallbackDelta;
          if (nextLines > curLines && nextLines > MAX_SRC_FILE_LINES) {
            deny(`Edit would grow ${rel} to ${nextLines} lines (> ${MAX_SRC_FILE_LINES}). Split responsibilities before adding more code.`);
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
