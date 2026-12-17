// opts.beforeClose (ui/modal/confirmModal.js; Visuals ▸ Reset All): it runs on a yes while the dialog is still up,
// so the close that follows plays in the motion it applied, and never on a Cancel, a Close or Escape.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';
import { registerConfirmModal } from '../../helpers/confirmModalRig.js';

const setup = (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const doc = installDom({ createElement: (tag) => createStubElement(tag, { select() {}, querySelector: () => createStubElement('span') }) }, {
    window: { matchMedia: () => ({ matches: true }), innerWidth: 1000, innerHeight: 800,
              addEventListener() {}, removeEventListener() {} },
    matchMedia: () => ({ matches: true }),
  });
  t.after(doc.restore);
  const { overlay } = registerConfirmModal(doc);
  const footer = createStubElement('div');
  doc.getElementById('confirm-modal-cancel').parentElement = footer;
  const modal = new StencilConfirmModal();
  modal.wire();
  const find = (id) => doc.getElementById(id) || footer.children.find((c) => c.id === id);
  return { modal, overlay, press: (id) => find(id).dispatch('click') };
};

const { StencilConfirmModal } = await import('../../../js/ui/modal/confirmModal.js');

test('a yes runs beforeClose once, before the dialog starts closing', async (t) => {
  const { modal, overlay, press } = setup(t);
  const seen = [];
  const answer = modal.ask('Reset?', { beforeClose: () => seen.push(overlay.classList.contains('modal-open')) });
  press('confirm-modal-confirm');
  assert.equal(await answer, true);
  assert.deepEqual(seen, [true], 'ran once, while still open');
});

test('a Cancel or a Close never runs it, nor does a later ask inherit it', async (t) => {
  const { modal, press } = setup(t);
  let runs = 0;
  const first = modal.ask('Reset?', { beforeClose: () => { runs += 1; } });
  press('confirm-modal-cancel');
  assert.equal(await first, false);
  const second = modal.ask('Reset?', { beforeClose: () => { runs += 1; } });
  press('confirm-modal-close');
  assert.equal(await second, false);
  const third = modal.ask('Other?');
  press('confirm-modal-confirm');
  assert.equal(await third, true);
  assert.equal(runs, 0);
});

test('askAlt runs it on Confirm alone, never on the extra button', async (t) => {
  const { modal, press } = setup(t);
  let runs = 0;
  const alt = modal.askAlt('Keep?', { altLabel: 'Both', beforeClose: () => { runs += 1; } });
  press('confirm-modal-alt');
  assert.equal(await alt, 'alt');
  assert.equal(runs, 0);
});
