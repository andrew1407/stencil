// The Top menu look reaches every toolbar control (js/ui/toolbar/arrange.js): each canon item names the
// elements it moves, each of those is in the toolbar markup, and every control in a row belongs to an item.
import test from 'node:test';
import assert from 'node:assert/strict';
import { ITEM_PARTS, TOOLBAR_ITEM_IDS } from '../../../js/ui/toolbar/arrange.js';
import { TOOLBAR_CANON } from '../../../js/core/settings/toolbarLayout.js';
import { toolbarImageSectionsHtml, toolbarStyleSectionsHtml } from '../../../js/ui/toolbar/sections.js';
import { toolbarPageSectionsHtml } from '../../../js/ui/toolbar/pageSections.js';
import { readFileSync } from 'node:fs';

const toolbarJs = readFileSync(new URL('../../../js/ui/toolbar/toolbar.js', import.meta.url), 'utf8');
const markup = toolbarImageSectionsHtml() + toolbarStyleSectionsHtml() + toolbarPageSectionsHtml() + toolbarJs;
const has = (sel) => {
  const id = /^#([\w-]+)$/.exec(sel)?.[1];
  if (id) return markup.includes(`id="${id}"`);
  const forId = /^label\[for="([\w-]+)"\]$/.exec(sel)?.[1];
  if (forId) return markup.includes(`for="${forId}"`);
  return markup.includes(`class="${sel.slice(1)}"`);
};

test('every canon item is wired, and nothing beyond the canon', () => {
  const canon = TOOLBAR_CANON.sections.flatMap((s) => s.items.map((it) => it.id));
  assert.deepEqual([...TOOLBAR_ITEM_IDS].sort(), [...canon].sort());
});

test('every element an item moves is in the toolbar markup', () => {
  for (const [id, sels] of Object.entries(ITEM_PARTS)) for (const sel of sels) assert.ok(has(sel), `${id}: ${sel}`);
});

test('the canon sections follow the markup order (arrange.js pairs them by position)', () => {
  const labels = [...markup.matchAll(/<div class="ctrl-section-label">([^<]+)<\/div>/g)].map((m) => m[1].replace('&amp;', '&'));
  assert.deepEqual(labels, TOOLBAR_CANON.sections.map((s) => s.title));
});

test('every id-named button and field in a section row is claimed by an item', () => {
  const claimed = new Set(Object.values(ITEM_PARTS).flat().map((s) => s.replace(/^#/, '')));
  const inRows = [...markup.matchAll(/<(?:button|select|input)\b[^>]*\bid="([\w-]+)"/g)].map((m) => m[1]);
  const free = inRows.filter((id) => !claimed.has(id)
    && !['toggle-controls', 'project-name-edit', 'project-name-accept', 'project-name-cancel', 'project-color-btn',
      'project-color-input', 'project-name-copy-btn', 'project-name-input', 'zoom-fit', 'zoom-out', 'zoom-in', 'zoom-input',
      'formula-x', 'formula-y', 'custom-page-width', 'custom-page-height', 'page-anchor'].includes(id));
  assert.deepEqual(free, []);
});
