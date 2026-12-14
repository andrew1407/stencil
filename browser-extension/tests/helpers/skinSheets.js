// Reading a skin's stylesheets against the browser's, for the per-skin css suites: one face's custom
// properties, the extension's and the browser's page-palette names to leave out, and a selector list split at its
// own commas.
import { readFileSync } from 'node:fs';

export const read = (rel) => readFileSync(new URL(`../../${rel}`, import.meta.url), 'utf8');
export const fold = (s) => s.replace(/\s+/g, ' ');

// Every `--x:` declaration of one `selector {` block, comments dropped and whitespace folded.
export const decls = (css, selector) => {
  const at = css.indexOf(`${selector} {`);
  if (at < 0) return {};
  const body = fold(css.slice(at, css.indexOf('\n}', at)).replace(/\/\*[\s\S]*?\*\//g, ''));
  return Object.fromEntries([...body.matchAll(/(--[\w-]+):([^;]+);/g)].map(([, n, v]) => [n, v.trim()]));
};

// The names each page's own palette takes (lib/theme/palette.css here, the browser's theme.css there).
export const EXTENSION_PAGE = ['--bg', '--panel', '--panel-2', '--line', '--text', '--muted', '--btn-ink', '--yellow',
  '--ok', '--check-a', '--check-b', '--drag-accent'];
export const BROWSER_PAGE = ['--bg-page', '--bg-container', '--bg-controls', '--bg-info', '--bg-coord-panel',
  '--bg-coord-table', '--bg-coord-even', '--bg-coord-hover', '--bg-coord-th', '--bg-tooltip', '--bg-tt-th', '--bg-tt-td',
  '--bg-sel-panel', '--bg-drop-hint', '--bg-keywords', '--border-main', '--border-canvas', '--border-coord',
  '--border-tooltip', '--border-sel', '--bg-sel-btn', '--bg-sel-btn-hov', '--text-sel-btn', '--border-hint', '--text-main',
  '--text-label', '--text-muted', '--section-title', '--settings-title', '--settings-label', '--text-info',
  '--text-coord-h3', '--text-sel-label', '--text-shortcut', '--text-key', '--text-empty', '--project-name-fg',
  '--project-name-shadow', '--text-tooltip', '--text-tt-header', '--input-bg', '--input-text', '--success', '--warning',
  '--disabled-bg', '--disabled-text', '--sb-track', '--resizer-grip', '--cell-hot',
  '--drag-accent', '--drag-shard'];   // the browser's drag rim and shards; the popup names its own --drag-accent
// --sk-* feed the browser's shared tile layer (browser/css/skin/tiles.css), which the extension's pages do not wear.
export const shared = (all, page) => Object.fromEntries(Object.entries(all).filter(([n]) => !page.includes(n) && !n.startsWith('--sk-')));

// A selector list split at its own commas, never at one inside :is() or :not().
export const topLevel = (sel) => {
  const parts = [''];
  let depth = 0;
  for (const c of sel) {
    depth += c === '(' ? 1 : c === ')' ? -1 : 0;
    if (c === ',' && depth === 0) parts.push(''); else parts[parts.length - 1] += c;
  }
  return parts.map((s) => s.trim()).filter(Boolean);
};

// Every rule's selectors, comments, @keyframes and @property bodies and @media heads dropped; a rule nested under `&`
// matches only inside its parent's selector, so the parent speaks for it.
export const selectors = (css) => {
  const flat = css.replace(/\/\*[\s\S]*?\*\//g, '').replace(/@keyframes[\w\s-]+\{(?:[^{}]*\{[^{}]*\})*[^{}]*\}/g, '')
    .replace(/@property[^{;]+(\{[^{}]*\}|;)/g, '').replace(/@media[^{]+\{/g, '').replace(/&[^{};]*\{[^{}]*\}/g, '');
  return [...flat.matchAll(/([^{}]+)\{[^{}]*\}/g)].flatMap(([, sel]) => topLevel(sel));
};
