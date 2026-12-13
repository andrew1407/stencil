// The assistant's status as the "…" trigger shows it (js/ui/chat/statusTip.js wireStatusTip, paintStatusRow): a
// provider's error text, a model's name, an endpoint and a paired host's name are printed as text, never parsed.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

const markup = [];
const tracked = (tag) => {
  const el = createStubElement(tag);
  let html = '';
  Object.defineProperty(el, 'innerHTML', { get: () => html, set: (v) => { html = String(v); markup.push(html); } });
  return el;
};
const doc = installDom({ createElement: tracked }, {
  window: { innerWidth: 1024, innerHeight: 768, addEventListener() {}, removeEventListener() {} },
  matchMedia: () => ({ matches: false }),
});
const { wireStatusTip, paintStatusRow } = await import('../../../js/ui/chat/statusTip.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });

const HOSTILE = '<img src=x onerror=alert(1)>';
const cellsOf = (tip) => tip.children[0].children.map((tr) => tr.children.map((c) => c.textContent));

test('the status table prints a hostile endpoint, model and error as text', () => {
  markup.length = 0;
  const host = createStubElement('button');
  let probe = { provider: 'openai', url: `https://${HOSTILE}`, model: HOSTILE, ok: false, detail: HOSTILE };
  const tip = wireStatusTip(host, () => probe);
  host.dispatch('pointerenter');
  const shown = doc.body.children.at(-1);
  assert.ok(shown.classList.contains('visible'));
  assert.deepEqual(cellsOf(shown).slice(1), [['Endpoint', HOSTILE], ['Model', HOSTILE], ['Status', HOSTILE]]);
  assert.ok(shown.children[1].textContent.includes(`at https://${HOSTILE}`), 'the foot names the endpoint as text');
  probe = { shared: true, host: HOSTILE, ok: true, provider: HOSTILE, model: HOSTILE };
  tip.refresh();
  assert.ok(cellsOf(shown).flat().some((text) => text.includes(HOSTILE)), 'a shared assistant names its host');
  assert.deepEqual(markup, [], 'nothing in the tip is set as markup');
  host.dispatch('pointerleave');
  assert.ok(!shown.classList.contains('visible'));
});

test('the touch menu\'s status row prints the same in one line, with its note', () => {
  markup.length = 0;
  const row = createStubElement('div');
  paintStatusRow(row, { provider: HOSTILE, ok: false, detail: HOSTILE });
  assert.deepEqual(row.children.map((c) => [c.className, c.textContent]),
    [['chat-more-status-line chat-status-error', `${HOSTILE} — ${HOSTILE}`]]);
  row.children.length = 0;
  paintStatusRow(row, { shared: true, host: HOSTILE, ok: null });
  assert.equal(row.children[0].textContent, `${HOSTILE}'s assistant — waiting for the host to say`);
  assert.equal(row.children[1].className, 'chat-more-status-note');
  assert.deepEqual(markup, []);
  assert.doesNotThrow(() => paintStatusRow(null, null), 'a surface with no such row paints nothing');
});
