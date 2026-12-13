// layout.css, components.css and animations.css are sheet SETS: css/layout/, css/components/,
// css/animations/. Tests that assert on "the stylesheet" read the concatenation, in
// index.html's link order — derived from index.html, never a hardcoded list, so it cannot drift.
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { sheetsOf } from '../../../tools/repo/cssInventory.mjs';

const ROOT = new URL('../..', import.meta.url);
const html = readFileSync(new URL('index.html', ROOT), 'utf8');

// `css/<name>.css` and every `css/<name>/…` both count, so a set reads the same before and
// after its sheet is split into a directory.
const concat = (name) => [...html.matchAll(/<link\s+rel="stylesheet"\s+href="([^"]+)"/g)]
  .map((m) => m[1])
  .filter((href) => href === `css/${name}.css` || href.startsWith(`css/${name}/`))
  .map((href) => readFileSync(new URL(href, ROOT), 'utf8'))
  .join('\n');

export const LAYOUT_CSS = concat('layout');
export const COMPONENTS_CSS = concat('components');
export const ANIMATIONS_CSS = concat('animations');

// The icon-motion section of the animations sheet, its comment header to the next section's.
export const ICON_MOTION_CSS = (() => {
  const from = ANIMATIONS_CSS.indexOf('/* ── Icon hover: every glyph mimes its own action');
  const to = ANIMATIONS_CSS.indexOf('/* ── App logo hover');
  if (from < 0 || to <= from) throw new Error('the icon-motion section is not where the tests expect it');
  return ANIMATIONS_CSS.slice(from, to);
})();

// The extension's twin sheets are sheet sets too; re-exported here so a parity assertion
// reaches both surfaces' stylesheets through one helper.
export { extensionAnimationsCss, extensionThemeCss } from './extensionCss.js';

// Every sheet index.html can wear, in cascade order: its own links, then each skin's (js/config/skinSheets.json),
// which the pre-paint script and ui/skin/load.js link after them.
export const appSheets = () => {
  const root = fileURLToPath(ROOT);
  const skins = JSON.parse(readFileSync(new URL('js/config/skinSheets.json', ROOT), 'utf8'));
  return [...sheetsOf(fileURLToPath(new URL('index.html', ROOT)), root),
    ...Object.values(skins).flat().map((name) => ({ name, css: readFileSync(new URL(name, ROOT), 'utf8') }))];
};
