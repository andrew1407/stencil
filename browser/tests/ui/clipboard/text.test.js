// The one copy every text-copying control takes (js/ui/clipboard/text.js): the async clipboard API where the page
// has it, else the copy command from a hidden field that is always taken away again, focus back where it was;
// the pairing codes' copy (ui/pair/copyText.js) shows the code's own box only when both refused.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubDocument, createStubElement } from '../../helpers/dom.js';
import { copyText } from '../../../js/ui/clipboard/text.js';
import { copyCode } from '../../../js/ui/pair/copyText.js';
import { copyWithNotice } from '../../../js/ui/share/deliver.js';
import { readFileSync } from 'node:fs';

// A page whose copy command answers `run()`; `seen` is the hidden field's text at each command.
const page = (run = () => true) => {
  const seen = [];
  const doc = createStubDocument({
    createElement: (tag) => createStubElement(tag, { select() {} }),
    execCommand: (cmd) => { seen.push([cmd, doc.body.children.at(-1)?.value]); return run(); },
  });
  doc.activeElement = createStubElement('button');
  return { doc, seen };
};

test('the async clipboard API takes the exact text, and no field is made', async () => {
  const { doc, seen } = page();
  const wrote = [];
  assert.equal(await copyText('a\nb — c', { doc, nav: { clipboard: { writeText: async (t) => { wrote.push(t); } } } }), true);
  assert.deepEqual([wrote, seen], [['a\nb — c'], []]);
});

test('a page with no clipboard API copies through a hidden field, removed again with focus given back', async () => {
  const { doc, seen } = page();
  assert.equal(await copyText('the code', { doc, nav: {} }), true);
  assert.deepEqual(seen, [['copy', 'the code']]);
  assert.equal(doc.body.children.length, 0, 'the field is gone');
  assert.equal(doc.activeElement.focusCalls.length, 1, 'focus is back on what held it');
});

test('a refused clipboard falls to the command; a command that throws still gives the field and focus back', async () => {
  const refused = { clipboard: { writeText: async () => { throw new Error('denied'); } } };
  const ok = page();
  assert.equal(await copyText('x', { doc: ok.doc, nav: refused }), true);
  const bad = page(() => { throw new Error('no command'); });
  assert.equal(await copyText('x', { doc: bad.doc, nav: {} }), false);
  assert.equal(bad.doc.body.children.length, 0);
  assert.equal(bad.doc.activeElement.focusCalls.length, 1);
  assert.equal(await copyText('x', { doc: page(() => false).doc, nav: {} }), false, 'a refusal is reported, not hidden');
  assert.equal(await copyText('x', { doc: null, nav: {} }), false, 'no page at all');
});

test('a pairing code shows its own box only when the page could not copy it', async (t) => {
  const prior = Object.getOwnPropertyDescriptor(globalThis, 'document');
  t.after(() => { if (prior) Object.defineProperty(globalThis, 'document', prior); else delete globalThis.document; });
  const box = { hidden: true };
  globalThis.document = page().doc;
  assert.equal(await copyCode('code', box), true);
  assert.equal(box.hidden, true);
  globalThis.document = page(() => false).doc;
  assert.equal(await copyCode('code', box), false);
  assert.equal(box.hidden, false, 'copied by hand from there');
});

test('a Copy entry on a page with no clipboard API still copies, through the hidden field', async (t) => {
  const priorDoc = Object.getOwnPropertyDescriptor(globalThis, 'document');
  const priorNav = Object.getOwnPropertyDescriptor(globalThis, 'navigator');
  t.after(() => {
    for (const [k, d] of [['document', priorDoc], ['navigator', priorNav]]) if (d) Object.defineProperty(globalThis, k, d); else delete globalThis[k];
  });
  const { doc, seen } = page();
  Object.defineProperty(globalThis, 'document', { value: doc, configurable: true, writable: true });
  Object.defineProperty(globalThis, 'navigator', { value: {}, configurable: true });
  await copyWithNotice(Promise.resolve('https://app.example/?project=x'), 'Link copied');
  assert.deepEqual(seen, [['copy', 'https://app.example/?project=x']]);
  globalThis.document = page(() => false).doc;
  await assert.rejects(copyWithNotice('x'), /refused the clipboard/);
});

// Each text copy goes through the one helper, so an http LAN page copies from every one of them.
test('the script editor, Open in…, a server\'s invite link and the Copy entries write through the helper', () => {
  for (const file of ['script/editor.js', 'modal/openInModal.js', 'connect/row.js', 'share/deliver.js']) {
    const src = readFileSync(new URL(`../../../js/ui/${file}`, import.meta.url), 'utf8');
    assert.doesNotMatch(src, /clipboard\.writeText/, file);
    assert.match(src, /from '\.\.\/clipboard\/text\.js'/, file);
  }
});
