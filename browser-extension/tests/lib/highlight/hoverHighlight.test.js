// lib/highlight/hoverHighlight.js: the injection wrapper that outlines the single element a
// hovered list row points at, in every frame, with the rules lib/highlight/color.js builds.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { highlightSourceOnTab } from '../../../src/lib/highlight/hoverHighlight.js';
import { listHoverRules } from '../../../src/lib/highlight/color.js';
import { installDom } from '../../helpers/domStub.js';
import { PAGE_KIT_FILE } from '../../../src/lib/pageKit/inject.js';

test('the outline is injected into EVERY frame, and true means some frame found it', async () => {
  const calls = [];
  const restore = installDom({
    chrome: { scripting: { executeScript: async (opts) => { calls.push(opts); return [{ result: false }, { result: true }]; } } },
  });
  try {
    assert.equal(await highlightSourceOnTab(7, 'https://x/y.png', '#ff0000'), true);
    assert.deepEqual(calls[0], { target: { tabId: 7, allFrames: true }, files: [PAGE_KIT_FILE] }, 'the kit goes first');
    assert.deepEqual(calls[1].target, { tabId: 7, allFrames: true });
    assert.deepEqual(calls[1].args, ['https://x/y.png', listHoverRules('#ff0000')]);
    assert.match(calls[1].args[1], /outline:4px solid #ff0000 !important/);
  } finally { restore(); }
});

test('a falsy source clears the outline, and a restricted page is false, never a throw', async () => {
  const calls = [];
  let restore = installDom({
    chrome: { scripting: { executeScript: async (o) => { calls.push(o); return [{ result: false }]; } } },
  });
  try {
    assert.equal(await highlightSourceOnTab(7, ''), false);
    assert.deepEqual(calls[1].args, ['', listHoverRules('#7c3aed')], 'and it defaults to the brand violet');
  } finally { restore(); }
  restore = installDom({ chrome: { scripting: { executeScript: async () => { throw new Error('cannot access'); } } } });
  try {
    assert.equal(await highlightSourceOnTab(7, 'https://x/y.png'), false);
  } finally { restore(); }
});

// The injected function itself, run over a stub page with the kit loaded as executeWithKit loads it.
test('in the page, a CSS background naming the source is the one element outlined', async () => {
  const { loadKit } = await import('../../helpers/pageKit.js');
  const { stubDoc, stubEl } = await import('../../helpers/domStub.js');
  let func = null;
  let restore = installDom({ chrome: { scripting: { executeScript: async (o) => { if (o.func) func = o.func; return []; } } } });
  try { await highlightSourceOnTab(7, 'x'); } finally { restore(); }
  await loadKit();
  const plain = stubEl('div');
  const target = stubEl('div', { _bg: 'url("https://cdn.example/a.png"), url("#paint")' });
  const doc = stubDoc({ querySelectorAll: (sel) => (sel === '*' ? [plain, target] : []) });
  restore = installDom({
    document: doc, location: new URL('https://page.example/'), innerHeight: 800, innerWidth: 800,
    getComputedStyle: (el, pseudo) => ({ backgroundImage: pseudo ? 'none' : (el._bg || 'none') }),
  });
  try {
    assert.equal(func('https://cdn.example/a.png', 'css'), true);
    assert.equal(target.getAttribute('data-stencil-listhover'), '');
    assert.equal(plain.getAttribute('data-stencil-listhover'), null);
    assert.equal(func('https://cdn.example/b.png', 'css'), false);
  } finally { restore(); }
});
