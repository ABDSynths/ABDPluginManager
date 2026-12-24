#!/usr/bin/env node
/**
 * @file build_webui.mjs
 * @brief Copia WebUI/src y tokens compartidos de ABDShared a WebUI/dist.
 */

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const SRC_DIR = path.join(ROOT, 'WebUI', 'src');
const DIST_DIR = path.join(ROOT, 'WebUI', 'dist');
const SHARED_TOKENS = path.resolve(ROOT, '..', 'ABDShared', 'Assets', 'styles', 'tokens', 'base-core.css');

function copyTree(src, dst) {
  fs.mkdirSync(dst, { recursive: true });
  for (const entry of fs.readdirSync(src, { withFileTypes: true })) {
    const s = path.join(src, entry.name);
    const d = path.join(dst, entry.name);
    if (entry.isDirectory()) copyTree(s, d);
    else fs.copyFileSync(s, d);
  }
}

fs.rmSync(DIST_DIR, { recursive: true, force: true });
copyTree(SRC_DIR, DIST_DIR);

if (fs.existsSync(SHARED_TOKENS)) {
  fs.copyFileSync(SHARED_TOKENS, path.join(DIST_DIR, 'tokens.css'));
} else {
  fs.writeFileSync(
    path.join(DIST_DIR, 'tokens.css'),
    ':root { --color-bg-base-rgb: 10, 14, 20; --color-panel-bg-rgb: 15, 22, 32; --color-panel-surface-rgb: 21, 31, 46; --color-accent-rgb: 0, 195, 255; --color-success-rgb: 0, 230, 118; --color-warning-rgb: 251, 191, 36; --color-danger-rgb: 217, 38, 56; --color-text-main-rgb: 240, 247, 255; --color-text-muted-rgb: 126, 155, 181; }\n',
    'utf8'
  );
}

console.log('[ABDPluginManager] WebUI/dist generado.');
