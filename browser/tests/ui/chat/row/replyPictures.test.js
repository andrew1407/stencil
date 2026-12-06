// A pictured reply in the transcript (llm-chat.md §14): its pictures below the text with Open & replace and
// Save a copy, built once; the menu's Save image as project / and open above the rest, plain or a submenu of the
// live destinations; and the styles every skin already draws (the CTA pill, the menu).
import { test } from 'node:test';
import assert from 'node:assert';
import { descendants, makeEl, stubDom } from '../../../helpers/chatTranscriptRig.js';
import { byClass, clickItem, itemLabels, makeEl as menuEl, menuOn, wiredRow } from '../../../helpers/chatRowMenuRig.js';
import { COMPONENTS_CSS } from '../../../helpers/css.js';

const PICS = [
  { dataUrl: 'data:image/png;base64,AAAA', mediaType: 'image/png', width: 40, height: 30 },
  { dataUrl: 'data:image/png;base64,BBBB', mediaType: 'image/png', width: 20, height: 10 },
];
const LOCAL = { kind: 'local', address: null, label: 'Locally' };
const SERVER = { kind: 'server', address: 'https://a.example', label: 'a.example' };
const actionsDouble = (destinations = [LOCAL]) => {
  const calls = [];
  return { calls, destinations: () => destinations, openReplace: (p) => calls.push(['openReplace', p]),
    saveCopy: (p) => calls.push(['saveCopy', p]), saveAs: (p, d, open) => calls.push(['saveAs', p, d, open]) };
};

test('the pictures sit after the text, in order, built once, each with its two buttons', async () => {
  stubDom();
  const { renderChatLog } = await import('../../../../js/ui/chat/view.js?pictures-render');
  const transcript = makeEl();
  const actions = actionsDouble();
  const log = [{ id: 1, role: 'assistant', text: 'Here.', pictures: PICS }];
  for (let i = 0; i < 3; i++) renderChatLog(transcript, log, { pictures: actions });
  const row = transcript.children[0];
  const boxes = descendants(row).filter((d) => d.classList.contains('chat-reply-pictures'));
  assert.strictEqual(boxes.length, 1, 'one box however often it repaints');
  assert.ok(row.children.indexOf(boxes[0]) === row.children.findIndex((c) => c.classList.contains('chat-msg-text')) + 1);
  const imgs = descendants(boxes[0]).filter((d) => d.classList.contains('chat-reply-picture-img'));
  assert.deepStrictEqual(imgs.map((i) => i.src), PICS.map((p) => p.dataUrl));
  const buttons = descendants(boxes[0]).filter((d) => d.classList.contains('chat-picture-cta'));
  assert.deepStrictEqual(buttons.map((b) => b.textContent), ['Open & replace', 'Save a copy', 'Open & replace', 'Save a copy']);
  buttons[0].fire('click', {});
  buttons[3].fire('click', {});
  assert.deepStrictEqual(actions.calls, [['openReplace', PICS[0]], ['saveCopy', PICS[1]]]);
  // A row without pictures has no box; a pending one shows none either.
  renderChatLog(transcript, [{ id: 1, role: 'assistant', text: 'Here.' }], { pictures: actions });
  assert.strictEqual(descendants(row).filter((d) => d.classList.contains('chat-reply-pictures')).length, 0);
});

test('menu model: Download picture, then Save image as project / and open lead a pictured reply, no separator', async () => {
  stubDom();
  const { chatRowMenuItems } = await import('../../../../js/ui/chat/view.js?pictures-model');
  const pictured = { role: 'assistant', text: 'x', pictures: PICS };
  const plain = chatRowMenuItems(pictured, { destinations: [LOCAL] });
  assert.deepStrictEqual(plain.map((i) => i.id), ['download', 'save', 'save', 'copy', 'insert']);
  assert.deepStrictEqual([plain[0].label, plain[0].what], ['Download picture', 'picture']);
  assert.deepStrictEqual(plain.slice(1, 3).map((i) => [i.label, i.dest.kind, i.open, !!i.items]),
    [['Save image as project', 'local', false, false], ['Save image as project and open', 'local', true, false]]);
  const live = chatRowMenuItems(pictured, { destinations: [LOCAL, SERVER] });
  assert.deepStrictEqual(live[2].items.map((d) => [d.label, d.open]), [['Locally', true], ['a.example', true]]);
  assert.deepStrictEqual(chatRowMenuItems({ role: 'assistant', text: 'x' }).map((i) => i.id), ['copy', 'insert']);
  assert.deepStrictEqual(chatRowMenuItems({ role: 'assistant', text: 'x', pictures: [] }).map((i) => i.id), ['copy', 'insert']);
});

test('a right-click on the second picture saves that one locally; and open opens it', async () => {
  const pictures = actionsDouble();
  const row = { role: 'assistant', text: 'Here.', pictures: PICS };
  const { body, transcript, rowEl } = await wiredRow(row, { pictures }, '-pictures-save');
  const fig = menuEl();
  fig.className = 'chat-reply-picture';
  fig.dataset.picture = '1';
  rowEl.appendChild(fig);
  const ev = { target: fig, clientX: 5, clientY: 5, preventDefault() {}, stopPropagation() {} };
  transcript.fire('contextmenu', ev);
  const menu = menuOn(body);
  assert.deepStrictEqual(itemLabels(menu), ['Download picture', 'Save image as project', 'Save image as project and open', 'Copy message', 'Insert into prompt']);
  assert.strictEqual(byClass(menu, 'ctx-sep').length, 0);
  clickItem(menu, 'Save image as project and open');
  assert.deepStrictEqual(pictures.calls, [['saveAs', PICS[1], LOCAL, true]]);
  assert.strictEqual(menuOn(body), null, 'the pick closed the menu');
});

test('with a live server each save entry is a submenu trigger, no action of its own', async () => {
  const pictures = actionsDouble([LOCAL, SERVER]);
  const row = { role: 'assistant', text: 'Here.', pictures: PICS };
  const { body, rightClick } = await wiredRow(row, { pictures }, '-pictures-sub');
  rightClick();
  const menu = menuOn(body);
  const subs = byClass(menu, 'has-sub');
  assert.deepStrictEqual(subs.map((b) => b.children[0].textContent), ['Save image as project', 'Save image as project and open']);
  assert.ok(subs.every((b) => byClass(b, 'project-menu-arrow').length === 1));
  assert.deepStrictEqual(pictures.calls, []);
});

test('every skin: the buttons are the CTA pills, the picture fits the bubble', () => {
  const css = COMPONENTS_CSS;
  assert.ok(css.includes('.chat-config-cta, .chat-reconnect-cta, .chat-picture-cta {'));
  const img = css.slice(css.indexOf('.chat-reply-picture-img {'), css.indexOf('}', css.indexOf('.chat-reply-picture-img {')));
  assert.ok(img.includes('max-width: 100%') && img.includes('height: auto') && img.includes('var(--border-main)'));
  assert.ok(!/#[0-9a-f]{3,6}\b/i.test(img), 'theme vars only, so light and dark both follow');
});
