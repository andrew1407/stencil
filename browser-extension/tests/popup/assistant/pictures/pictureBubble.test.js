// src/popup/assistant/pictures/{view,bubble}.js — a reply's pictures decoded and capped, drawn under
// the bubble with Open & replace / Save a copy (llm-chat.md §14.1), its origin (§14.3), and the
// two entries its menu leads with (§14.2).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { appendPictures, pictureAt, preparePictures } from '../../../../src/popup/assistant/pictures/view.js';
import { createPictureBubbles, turnOrigin } from '../../../../src/popup/assistant/pictures/bubble.js';
import { stubDoc, stubEl } from '../../../helpers/domStub.js';

const img = (data, mediaType = 'image/png') => ({ mediaType, data });
const sizes = { A: [10, 20], B: [9000, 10], C: [0, 0], WIDE: [8192, 4096], HUGE: [8192, 4097] };
const decode = async ({ dataUrl }) => {
  const key = dataUrl.slice(dataUrl.indexOf(',') + 1);
  if (key === 'BAD') throw new Error('undecodable');
  const [width, height] = sizes[key];
  return { width, height };
};

test('every round decodes its pictures once; past maxSide, empty or undecodable is dropped and counted', async () => {
  const result = { images: [img('A'), img('B'), img('BAD')], dropped: 1, continuation: { images: [img('C'), img('A')] } };
  await preparePictures(result, { decode, maxSide: 8192 });
  assert.deepEqual(result.pictures.map((p) => [p.data, p.width, p.height]), [['A', 10, 20]]);
  assert.equal(result.pictures[0].dataUrl, 'data:image/png;base64,A');
  assert.equal(result.dropped, 3);
  assert.equal(result.continuation.pictures.length, 1);
  assert.equal(result.continuation.dropped, 1);
});

test('a picture within maxSide but past maxPixels is dropped too; one at maxPixels is kept', async () => {
  const result = { images: [img('WIDE'), img('HUGE')] };
  await preparePictures(result, { decode, maxSide: 8192 });
  assert.deepEqual([result.pictures.map((p) => p.data), result.dropped], [['WIDE'], 1]);
});

const bubbleEl = () => {
  const el = stubEl('div');
  const menuBtn = stubEl('button');
  menuBtn.classList.add('msg-menu-btn');
  el.append(stubEl('span'), menuBtn);
  el.insertBefore = (node, ref) => { node.parent = el; el.children.splice(ref ? el.children.indexOf(ref) : el.children.length, 0, node); };
  return el;
};

test('pictures sit under the text, before the ⋯ trigger, each with its two buttons in order', () => {
  const doc = stubDoc();
  const bubble = bubbleEl();
  const got = [];
  const pics = [{ ...img('A'), dataUrl: 'data:image/png;base64,A', width: 10, height: 20 }];
  const wrap = appendPictures(bubble, pics, { onOpen: (p) => got.push(['open', p]), onSave: (p) => got.push(['save', p]), doc });
  assert.equal(bubble.children[1], wrap);
  assert.ok(bubble.classList.contains('msg-pictured'));
  const [image, row] = wrap.children[0].children;
  assert.equal(image.src, pics[0].dataUrl);
  assert.deepEqual([image.width, image.height], [10, 20]);
  assert.deepEqual(row.children.map((b) => b.children[0].text), ['Open & replace', 'Save a copy']);
  row.children[0].click();
  row.children[1].click();
  assert.deepEqual(got.map(([k, p]) => [k, p === pics[0]]), [['open', true], ['save', true]]);
  assert.equal(appendPictures(bubble, [], { onOpen() {}, onSave() {}, doc }), null);
});

test('the menu saves the right-clicked picture, else the first', () => {
  const pics = [{ n: 0 }, { n: 1 }];
  const fig = { dataset: { index: '1' } };
  assert.equal(pictureAt(pics, { closest: () => fig }), pics[1]);
  assert.equal(pictureAt(pics, { closest: () => null }), pics[0]);
  assert.equal(pictureAt(pics, null), pics[0]);
});

test('the origin is the first attached image, by listing entry or by name, else the plan\'s attach', () => {
  const listing = [{ name: 'one.png' }, { name: 'Shared', shared: true, serverUrl: 'https://s.test' }];
  assert.deepEqual(turnOrigin([{ index: 1 }], null, listing), { name: 'Shared', serverUrl: 'https://s.test' });
  assert.deepEqual(turnOrigin([{ name: 'drop.jpg' }], null, listing), { name: 'drop.jpg', serverUrl: '' });
  const result = { cards: [], continuation: { cards: [{ kind: 'attach', attached: [0] }] } };
  assert.deepEqual(turnOrigin([], result, listing), { name: 'one.png', serverUrl: '' });
  assert.deepEqual(turnOrigin([], null, listing), { name: '', serverUrl: '' });
});

const viewStub = () => ({ cards: [], warns: [], msgMeta: new Map(),
  addCard(icon, text, ok) { this.cards.push({ icon, text, ok }); }, addWarn(t) { this.warns.push(t); } });

test('a pictured bubble\'s menu leads with plain saves, or destination submenus once a server is live', async () => {
  const calls = [];
  const actions = { saveTo: async (p, o, d, opts) => { calls.push([d.kind, opts.open]); return { name: 'n', where: 'locally' }; } };
  let conns = [];
  const view = viewStub();
  const bubbles = createPictureBubbles({ view, actions, getConnections: () => conns });
  assert.deepEqual(bubbles.menuLead({ pictures: [] }), []);
  const target = { pictures: [{ n: 0 }], origin: { name: 'x' }, clicked: null };
  const plain = bubbles.menuLead(target);
  assert.deepEqual(plain.map((e) => [e.label, !!e.children]), [
    ['Download picture', false], ['Save image as project', false], ['Save image as project and open', false]]);
  plain[2].run();
  conns = [{ url: 'https://s.test' }];
  const sub = bubbles.menuLead(target).slice(1);
  assert.deepEqual(sub[0].children.map((c) => [c.label, c.icon]), [['Locally', 'monitor'], ['s.test', 'server']]);
  sub[0].children[1].run();
  await new Promise((r) => setTimeout(r, 0));
  assert.deepEqual(calls, [['local', true], ['server', false]]);
  assert.deepEqual(view.cards.map((c) => c.text), ['Saved and opened “n” locally', 'Saved “n” locally']);
});

test('show draws the pictures, records them on the bubble\'s menu meta and warns once for the dropped', () => {
  const view = viewStub();
  const bubbles = createPictureBubbles({ view, actions: {} });
  const pics = [{ ...img('A'), dataUrl: 'data:image/png;base64,A', width: 1, height: 1 }];
  const restore = globalThis.document;
  globalThis.document = stubDoc();
  try {
    const bubble = bubbleEl();
    bubbles.show(bubble, { pictures: pics, origin: { name: 'o' }, dropped: 2 });
    assert.deepEqual(view.msgMeta.get(bubble), { pictures: pics, origin: { name: 'o' } });
    assert.deepEqual(view.warns, ['2 pictures from the model were dropped (unsupported or too large)']);
    const plain = bubbleEl();
    bubbles.show(plain, { pictures: [], dropped: 0 });
    assert.equal(view.msgMeta.has(plain), false);
    assert.equal(view.warns.length, 1);
  } finally {
    globalThis.document = restore;
  }
});

test('a failed action is told, not thrown', async () => {
  const view = viewStub();
  const actions = { saveTo: async () => { throw new Error('HTTP 500'); } };
  const lead = createPictureBubbles({ view, actions }).menuLead({ pictures: [{}], origin: null });
  lead[1].run();
  await new Promise((r) => setTimeout(r, 0));
  assert.equal(view.cards[0].text, 'Could not save the picture: HTTP 500');
  assert.equal(view.cards[0].ok, false);
});
