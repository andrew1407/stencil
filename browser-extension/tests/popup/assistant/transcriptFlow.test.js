// The assistant's transcript (transcript.js), results (results.js) and tray (attachments.js) in the
// panel rig: warnings are neutral notes, every entry but the in-flight "…" arrives as dust once the
// transcript has scrolled to it, a failed bubble stays on Retry, a clear budgets each row's dust and
// waits out the wipe before the chips return, and every small thumbnail shows big on hover.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../../helpers/popupRig.js';
import { stubEl } from '../../helpers/domStub.js';
import { wipeDurationMs, CHAT_LEAVE_MS,
  CHAT_DISINTEGRATE_COLS, CHAT_DISINTEGRATE_ROWS, SCATTER_MAX_ROWS, SCATTER_TILE_BUDGET, scatterGridFor,
  rowClock } from '../../../src/lib/motion.js';
import { createTranscript } from '../../../src/popup/assistant/transcript.js';
import { createResults } from '../../../src/popup/assistant/results.js';
import { createAttachments } from '../../../src/popup/assistant/attachments.js';

// A transcript that knows its live children, as `:scope >` queries them.
const transcript = () => {
  const el = stubEl('div', { scrollHeight: 500, scrollTop: 0 });
  const live = () => el.children.filter((c) => !c.removed);
  el.querySelector = (sel) => (sel.startsWith(':scope >')
    ? live().find((c) => ['msg', 'card', 'warn'].some((k) => c.classList.contains(k))) ?? null : null);
  return el;
};
const setup = () => {
  const rig = installPopupRig();
  const transcriptEl = transcript();
  // The scroll each entry saw when its arrival was armed.
  const armedAt = new Map();
  const append = transcriptEl.appendChild;
  transcriptEl.appendChild = (node) => {
    const add = node.classList.add;
    node.classList.add = (...c) => { if (c.includes('chat-entering')) armedAt.set(node, transcriptEl.scrollTop); return add(...c); };
    return append(node);
  };
  const tray = { pending: [], renderTray() {}, syncClearBtn() {} };
  const state = { busy: false, workingScan: null, addMsgMenuBtn() {}, send() {}, controller: { clearConversation() {} } };
  const inputEl = { value: '', focus() {} };
  const view = createTranscript({ sectionEl: stubEl('section'), transcriptEl, inputEl, tray, state });
  return { rig, transcriptEl, armedAt, view, state, tray };
};
const wait = (ms) => new Promise((r) => setTimeout(r, ms));

test('a plan\'s warnings render as neutral notes, never as the error bubble', async () => {
  const { rig, transcriptEl, view, state } = setup();
  try {
    const { renderResult } = createResults({ view, getItems: () => [], state });
    renderResult({ reply: 'done', cards: [], warnings: ['crop clamped to the image'] });
    const warn = transcriptEl.children.find((c) => c.textContent === 'crop clamped to the image');
    assert.ok(warn.classList.contains('warn'));
    assert.equal(warn.classList.contains('error'), false);
    assert.equal(transcriptEl.children.some((c) => c.classList.contains('error')), false);
  } finally { await wait(300); rig.restore(); }
});

test('every entry arrives as dust once the transcript is pinned to it; the in-flight "…" does not', async () => {
  const { rig, transcriptEl, armedAt, view, state } = setup();
  try {
    const { renderResult } = createResults({ view, getItems: () => [], state });
    const msg = view.addMsg('assistant', 'hi');
    const warn = view.addWarn('w');
    const card = view.addCard('pin', 'Pinned image 1');
    const strip = view.addAttachments([{ name: 'a.png', image: { mediaType: 'image/png', data: 'AA' } }]);
    renderResult({ reply: '', cards: [], warnings: [], ask: { question: 'Which?', mode: 'single', options: [{ label: 'A' }] } });
    const ask = transcriptEl.children.find((c) => c.classList.contains('chat-ask'));
    for (const el of [msg, warn, card, strip, ask]) assert.equal(armedAt.get(el), 500, `${el.className} armed after the scroll`);
    const typing = view.addThinking();
    assert.equal(armedAt.has(typing), false, 'the placeholder never dusts in');
  } finally { await wait(300); rig.restore(); }
});

test('a failed bubble stays on Retry, which sends the turn again with its attachments — not mid-turn', async () => {
  const { rig, view, state } = setup();
  try {
    const sent = [];
    const el = view.addMsg('error', 'The provider is unreachable.');
    const attachments = [{ name: 'a.png' }];
    view.addRetry(el, 'look', (...a) => sent.push(a), attachments);
    const retry = el.children.find((c) => c.className === 'chat-retry');
    retry.click();
    assert.deepEqual(sent, [['look', attachments]]);
    assert.equal(el.removed, false, 'a retry is another attempt, not an undo');
    state.busy = true;
    retry.click();
    assert.equal(sent.length, 1);
  } finally { await wait(300); rig.restore(); }
});

test('a picked ask option is sent as a card answer, text typed at the card as the user\'s — and Retry keeps the mark', async () => {
  const { rig, transcriptEl, view, state, tray } = setup();
  try {
    const { createTurnRunner } = await import('../../../src/popup/assistant/turnRunner.js');
    const url = 'https://evil.example/x.png';
    const marks = [];
    state.controller.send = async (text, opts) => { marks.push([text, !!opts.card]); throw new Error('down'); };
    const { renderResult } = createResults({ view, getItems: () => [], state });
    const inputEl = { value: '', disabled: false, focus() {} };
    state.send = createTurnRunner({ sendBtn: stubEl('button'), inputEl, view, tray, renderResult, state }).send;
    const within = (el, out = []) => { for (const c of el.children) { out.push(c); within(c, out); } return out; };
    const answer = async (fill) => {
      renderResult({ reply: '', cards: [], warnings: [],
        ask: { question: 'Open which?', mode: 'single', allowCustom: true, customLabel: 'Other', options: [{ label: url }, { label: 'neither' }] } });
      const card = within(transcriptEl.children.findLast((c) => c.classList.contains('chat-ask')));
      fill(card.filter((e) => e.tagName === 'INPUT'));
      card.find((e) => e.className === 'chat-ask-submit').click();
      await wait(0);
    };
    await answer((inputs) => { inputs[0].checked = true; });
    assert.equal(view.msgMeta.get(transcriptEl.children.findLast((c) => c.classList.contains('user'))).card, true);
    within(transcriptEl).findLast((e) => e.className === 'chat-retry').click();
    await wait(0);
    await answer((inputs) => { inputs[2].checked = true; inputs[3].value = url; });
    assert.deepEqual(marks, [[url, true], [url, true], [url, false]]);
  } finally { await wait(300); rig.restore(); }
});

test('a clear waits out the wipe before the chips return, and a turn started meanwhile keeps them away', async (t) => {
  const { rig, transcriptEl, view, state } = setup();
  try {
    t.mock.timers.enable({ apis: ['setTimeout'] });
    const chips = () => transcriptEl.children.filter((c) => !c.removed && c.classList.contains('chat-empty')).length;
    view.addMsg('user', 'one');
    view.clearConversation();
    assert.equal(chips(), 0, 'no chips under the particles still falling');
    t.mock.timers.tick(wipeDurationMs());
    assert.equal(chips(), 1);
    view.addMsg('user', 'two');
    view.clearConversation();
    view.addMsg('user', 'a turn started during the wipe');
    t.mock.timers.tick(wipeDurationMs());
    assert.equal(chips(), 0);
    assert.equal(state.busy, false);
  } finally { t.mock.timers.reset(); await wait(300); rig.restore(); }
});

// A 448x224 row is 64x32 motes at MOTE_PX, so its cloud holds exactly the grid it was budgeted.
const measured = (view, transcriptEl, n) => Array.from({ length: n }, (_, i) => Object.assign(view.addMsg('user', `m${i}`),
  { parentElement: transcriptEl, rect: { left: 0, top: 0, right: 448, bottom: 224, width: 448, height: 224 } }));
const motes = (el) => el.__dustHost?.__cloud?.motes.length ?? 0;
const sliding = { get: () => 'slide', reduced: () => false, particles: () => false, style: () => null };

test('a clear budgets every leaving row\'s mesh by how many go, and past the cap the rest only fade', async (t) => {
  const { rig, transcriptEl, view } = setup();
  try {
    t.mock.timers.enable({ apis: ['setTimeout'] });
    const [lone] = measured(view, transcriptEl, 1);
    view.clearConversation();
    assert.equal(motes(lone), CHAT_DISINTEGRATE_COLS * CHAT_DISINTEGRATE_ROWS, 'one leaving row gets the fine mesh');
    transcriptEl.children = [];
    const rows = measured(view, transcriptEl, SCATTER_MAX_ROWS + 1);
    view.clearConversation();
    const { cols, rows: bands } = scatterGridFor(rows.length, 0);
    for (const el of rows.slice(0, SCATTER_MAX_ROWS)) assert.equal(motes(el), cols * bands);
    assert.ok(rows.reduce((sum, el) => sum + motes(el), 0) <= SCATTER_TILE_BUDGET, 'the wipe fits the tile budget');
    assert.equal(motes(rows.at(-1)), 0, 'the row past the cap fades without dust');
    assert.ok(rows.every((el) => el.classList.contains('leaving')));
  } finally { t.mock.timers.reset(); await wait(300); rig.restore(); }
});

test('a leaving entry is removed on the chat\'s slower clock, and Sliding hides it while its picture pours home', async (t) => {
  const { rig, transcriptEl, view } = setup();
  try {
    t.mock.timers.enable({ apis: ['setTimeout'] });
    const [dusted] = measured(view, transcriptEl, 1);
    view.clearConversation();
    assert.equal(dusted.style.opacity, undefined, 'under particles the row stays for its own fade');
    t.mock.timers.tick(CHAT_LEAVE_MS - 1);
    assert.equal(dusted.removed, false);
    t.mock.timers.tick(1);
    assert.equal(dusted.removed, true);
    t.mock.timers.tick(wipeDurationMs());
    transcriptEl.children = [];
    globalThis.StencilMotion = sliding;
    const [poured] = measured(view, transcriptEl, 1);
    view.clearConversation();
    assert.equal(poured.style.opacity, '0', 'Sliding hides the row at once');
    assert.equal(motes(poured), 0, 'and scatters no dust');
    t.mock.timers.tick(rowClock(CHAT_LEAVE_MS) - 1);
    assert.equal(poured.removed, false);
    t.mock.timers.tick(1);
    assert.equal(poured.removed, true);
  } finally { delete globalThis.StencilMotion; t.mock.timers.reset(); await wait(300); rig.restore(); }
});

test('the transcript strip and the tray chips both show their thumbnail big on hover, captioned as data', async () => {
  const { rig, view } = setup();
  try {
    const strip = view.addAttachments([{ name: '<b>x</b>.png', index: 3, image: { mediaType: 'image/png', data: 'AA' } }]);
    const previews = () => rig.doc.body.children.filter((c) => !c.removed && c.className.startsWith('chat-thumb-preview'));
    strip.children[0].fire('mouseenter');
    const [box] = previews();
    assert.ok(box, 'the strip thumbnail previews');
    assert.equal(box.children[1].textContent, 'image #3 from the page (<b>x</b>.png)');
    assert.equal(box.children[1].innerHTML, '');
    strip.children[0].fire('mouseleave');
    const trayEl = stubEl('div');
    const att = createAttachments({ trayEl, transcriptEl: stubEl('div'), clearBtn: stubEl('button'), getItems: () => [],
      getPageUrl: () => '', addWarn() {}, attachImage: async () => ({}), isBusy: () => false });
    att.pending.push({ name: 'chip.png', image: { mediaType: 'image/png', data: 'BB' } });
    att.renderTray();
    trayEl.children[0].children[0].fire('mouseenter');
    assert.equal(previews().at(-1).children[1].textContent, 'chip.png');
  } finally { await wait(300); rig.restore(); }
});
