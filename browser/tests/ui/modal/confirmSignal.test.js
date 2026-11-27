// An ask taken back through opts.signal (ui/modal/confirmModal.js; a withdrawn pairing invite): it answers as
// a Cancel would — also when the signal was aborted before the ask ran, which then opens nothing — and its
// abort listener leaves the signal with the answer, whoever gave it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const IDS = ['confirm-modal-close', 'confirm-modal-cancel', 'confirm-modal-confirm',
             'confirm-modal-title-text', 'confirm-modal-title-icon', 'confirm-modal-message',
             'confirm-modal-confirm-text', 'confirm-modal-cancel-text'];

const setup = (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const body = createStubElement('div');
  const box = createStubElement('div', { getBoundingClientRect: () => ({ left: 0, top: 0, width: 200, height: 100, bottom: 100 }) });
  const overlay = createStubElement('div', {
    querySelector: (sel) => (sel === '.settings-body' ? body : sel === '.app-modal' ? box : null),
  });
  const doc = installDom({ createElement: (tag) => createStubElement(tag, { select() {} }) }, {
    window: { matchMedia: () => ({ matches: true }), innerWidth: 1000, innerHeight: 800,
              addEventListener() {}, removeEventListener() {} },
    matchMedia: () => ({ matches: true }),   // reduced motion: no flight to drive
  });
  t.after(doc.restore);
  doc.register('confirm-modal-overlay', overlay);
  for (const id of IDS) doc.register(id, createStubElement('button', { id }));
  doc.getElementById('confirm-modal-cancel').parentElement = createStubElement('div');
  const modal = new StencilConfirmModal();
  modal.wire();
  return { modal, overlay, body, press: (id) => doc.getElementById(id).dispatch('click') };
};

const { StencilConfirmModal } = await import('../../../js/ui/modal/confirmModal.js');

// A signal that counts its listeners; `abort()` fires them as the platform's would.
const countedSignal = () => {
  const live = new Set();
  return {
    aborted: false, live,
    addEventListener: (_type, fn) => live.add(fn),
    removeEventListener: (_type, fn) => live.delete(fn),
    abort() { this.aborted = true; for (const fn of [...live]) { live.delete(fn); fn(); } },
  };
};
const settled = (p) => Promise.race([p.then((v) => ({ v })), new Promise((r) => setImmediate(() => r('pending')))]);

test('an ask whose signal is already aborted opens nothing and answers as a Cancel', async (t) => {
  const { modal, overlay, body } = setup(t);
  const gone = new AbortController();
  gone.abort();
  assert.deepEqual(await settled(modal.ask('Join?', { signal: gone.signal })), { v: false });
  assert.deepEqual(await settled(modal.askAlt('Where?', { signal: gone.signal })), { v: null });
  assert.deepEqual(await settled(modal.prompt('Name', { signal: gone.signal })), { v: null });
  assert.ok(!overlay.classList.contains('modal-open'), 'never shown');
  assert.equal(body.children.length, 0, 'no prompt row left behind');
});

test('an aborted ask leaves the one already on show alone', async (t) => {
  const { modal, overlay, press } = setup(t);
  const first = modal.ask('Replace?');
  const gone = new AbortController();
  gone.abort();
  assert.deepEqual(await settled(modal.ask('Join?', { signal: gone.signal })), { v: false });
  assert.ok(overlay.classList.contains('modal-open'), 'the first question still stands');
  press('confirm-modal-confirm');
  assert.equal(await first, true);
});

test('an abort while it is up closes it; any other answer takes the listener off the signal', async (t) => {
  const { modal, overlay, press } = setup(t);
  const a = countedSignal();
  const asked = modal.ask('Join?', { signal: a });
  assert.equal(a.live.size, 1);
  a.abort();
  assert.equal(await asked, false);
  assert.ok(!overlay.classList.contains('modal-open'));

  const b = countedSignal();
  const answered = modal.ask('Join?', { signal: b });
  press('confirm-modal-confirm');
  assert.equal(await answered, true);
  assert.equal(b.live.size, 0, 'answered: nothing left on the signal');

  const c = countedSignal();
  const replaced = modal.ask('Join?', { signal: c });
  const next = modal.ask('Replace?');
  assert.equal(await replaced, false);
  assert.equal(c.live.size, 0, 'replaced by a newer ask: given back too');
  c.abort();
  assert.ok(overlay.classList.contains('modal-open'), 'and its late abort does not close the newer one');
  press('confirm-modal-cancel');
  assert.equal(await next, false);
});
