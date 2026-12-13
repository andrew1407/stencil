// The scroll-reveal mask (js/ui/motion.js): it softens only the edge the scroller is really
// clipping, the wipe reads those feathers, and a repaint keeps the classes motion.js owns.
import { test } from 'node:test';
import assert from 'node:assert';
import {
  revealFeather, observeReveal, REVEAL_FEATHER, REVEAL_SMOOTH_FEATHER, REVEAL_ITEM_CLASS, REVEAL_IN_CLASS,
  REVEAL_MASKED_CLASS, REVEAL_ENTERING_CLASS, REVEAL_SMOOTH_CLASS, REVEAL_NO_TRIGGER_CLASS, CHAT_ENTERING_CLASS,
} from '../../../js/ui/motion.js';
import { makeEl, stubDom, rowsOf } from '../../helpers/chatTranscriptRig.js';
import { revealScroller } from '../../helpers/revealRig.js';

// ── The scroll-reveal mask must only sand the edge that is actually cut ─────
test('revealFeather softens only the edge the scroller is really clipping', () => {
  const H = 500;
  // Fully visible: nothing to soften at either end.
  assert.deepStrictEqual(revealFeather(20, 200, H), { in: '0%', out: '0%' });
  // Clipped at the TOP only — the bottom is on screen, so it stays hard, or the sanded edge
  // becomes a speckled second copy of the last line and swallows the "…" trigger.
  assert.deepStrictEqual(revealFeather(-120, 26, H), { in: REVEAL_FEATHER, out: '0%' });
  // Clipped at the BOTTOM only.
  assert.deepStrictEqual(revealFeather(400, 600, H), { in: '0%', out: REVEAL_FEATHER });
  // Taller than the scroller: both ends are genuinely cut.
  assert.deepStrictEqual(revealFeather(-50, 900, H), { in: REVEAL_FEATHER, out: REVEAL_FEATHER });
  // Flush with an edge is NOT clipped (half-pixel slack).
  assert.deepStrictEqual(revealFeather(0, H, H), { in: '0%', out: '0%' });
  assert.deepStrictEqual(revealFeather(-0.4, H + 0.4, H), { in: '0%', out: '0%' });
});

// The mask wipe reads those feathers as vars (both spellings, no hard-coded 10%): tests/ui/cssContracts/chat-transcript.test.js.
test('the reveal observer publishes the feathers', (t) => {
  // Clipped at the top only: the grain row publishes the feather there and a hard bottom.
  const { root, els: [top, bottom], frame, restore } = revealScroller([[-120, 146], [400, 200]]);
  t.after(restore);
  observeReveal(root, '[data-row]');
  frame();
  assert.deepStrictEqual([top.prop('--fade-in'), top.prop('--fade-out')], [REVEAL_FEATHER, '0%']);
  assert.deepStrictEqual([bottom.prop('--fade-in'), bottom.prop('--fade-out')], ['0%', REVEAL_FEATHER]);
  const text = revealScroller([[-120, 146]]);
  observeReveal(text.root, '[data-row]', { smooth: true });
  text.frame();
  assert.strictEqual(text.els[0].prop('--fade-in'), REVEAL_SMOOTH_FEATHER, 'a text row feathers a fixed band');
});

test('a repaint keeps the motion classes motion.js owns, mask state included', async () => {
  stubDom();
  const { renderChatLog } = await import('../../../js/ui/chat/view.js?render-motion');
  // Named by motion.js's own constants — a retyped list is what dropped .reveal-masked,
  // and the observer's "changed?" cache then never put it back.
  const owned = [REVEAL_ITEM_CLASS, REVEAL_IN_CLASS, REVEAL_MASKED_CLASS, REVEAL_ENTERING_CLASS,
    REVEAL_SMOOTH_CLASS, REVEAL_NO_TRIGGER_CLASS, CHAT_ENTERING_CLASS];
  const transcript = makeEl();
  const log = [{ id: 1, role: 'user', text: 'hi' }];
  renderChatLog(transcript, log, {});
  const row = rowsOf(transcript)[0];
  for (const c of owned) row.classList.add(c);
  log[0].text = 'hi there';
  renderChatLog(transcript, log, {});
  for (const c of owned) assert.ok(row.classList.contains(c), `motion.js's ${c} survives the repaint`);
  // The observer writes the smooth-fade and no-trigger flags only when they CHANGE, so a
  // repaint that dropped one left the row grainy until the next threshold crossing.
  for (const c of ['reveal-item', 'reveal-masked', 'reveal-entering', 'reveal-smooth', 'reveal-no-trigger']) {
    assert.ok(row.classList.contains(c), `${c} survives the repaint`);
  }
  // One turn appends two rows (the message, then the pending "…"), so the second append
  // repaints the first: the arrival veil has to survive that repaint.
  assert.ok(row.classList.contains('chat-entering'), 'the arrival veil survives the repaint');
  assert.ok(row.classList.contains('chat-msg-user'), 'and the row still carries its own classes');
});
