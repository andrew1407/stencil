// createChatController (js/llm/chat/controller.js): the wire shape of a turn — variant
// exports, the history record, and the system prompt the browser profile assembles.
import { test } from 'node:test';
import assert from 'node:assert';
import PROMPT_ASSET from '../../../../common/config/llm/systemPrompt.json' with { type: 'json' };
import { splitDataUrl } from '../../../js/llm/chat/controller.js';
import {
  makeClient, chatOnlyReply, variantPlan, pngUrl, makeController,
} from '../../helpers/chatControllerRig.js';

test('splitDataUrl splits a data URL into the LlmImage wire shape', () => {
  assert.deepStrictEqual(splitDataUrl('data:image/png;base64,AAAA'), { mediaType: 'image/png', data: 'AAAA' });
  assert.strictEqual(splitDataUrl('http://x/y.png'), null);
});

test('a 2-variant plan → 2 exports (no base snapshot), thumbnails returned', async () => {
  const client = makeClient(variantPlan);
  const { controller, calls, exported } = makeController(client);

  const entry = await controller.send('make variants');
  assert.strictEqual(entry.reply, 'Two takes for you.');
  assert.strictEqual(entry.chatOnly, false);
  assert.deepStrictEqual(entry.warnings, []);
  // One export per variant — no base snapshot: crop/rotate variants are undone on the model.
  assert.deepStrictEqual(exported, [pngUrl('EXP0'), pngUrl('EXP1')]);
  assert.deepStrictEqual(entry.results, [
    { label: 'sepia', dataUrl: pngUrl('EXP0') },
    { label: 'cropped', dataUrl: pngUrl('EXP1') },
  ]);
  // The top-level action and each variant's own op run exactly once; the sepia variant is
  // undone by restoring settings (the stub's crop never moves the rect — nothing to re-commit).
  assert.equal(calls.filter((c) => c[0] === 'rotateLeft').length, 1);
  assert.equal(calls.filter((c) => c[0] === 'crop').length, 1);
  assert.ok(calls.some((c) => c[0] === 'apply' && c[1].filter === 'sepia'));
  assert.deepStrictEqual(calls.filter((c) => c[0] === 'load'), []);
});

test('the editorHistory capability reaches every variant and ask preview: marked once, rewound after each', async () => {
  const log = [];
  const editorHistory = { mark: () => { log.push('mark'); return log.length; }, rewind: (m) => log.push(`rewind ${m}`) };
  const ask = { question: 'Which?', options: [{ label: 'L', actions: [{ op: 'rotate', dir: 'left' }] }, { label: 'R', actions: [{ op: 'rotate', dir: 'right' }] }] };
  const askReply = JSON.stringify({ version: 1, reply: 'Which way?', ask });
  const { controller } = makeController(makeClient([variantPlan, askReply]), { editorHistory });
  await controller.send('make variants');
  assert.deepStrictEqual(log, ['mark', 'rewind 1', 'rewind 1']);
  log.length = 0;
  const entry = await controller.send('turn it');
  assert.strictEqual(entry.askPreviews.length, 2);
  assert.deepStrictEqual(log, ['mark', 'rewind 1', 'rewind 1']);
});

test('history keeps the wire shape: user turn + RAW assistant text, chat-only turns too', async () => {
  const client = makeClient([variantPlan, chatOnlyReply]);
  const { controller } = makeController(client);

  await controller.send('make variants');
  assert.deepStrictEqual(controller.history, [
    // The user turn carries the auto-attached working image (§7).
    { role: 'user', text: 'make variants', images: [splitDataUrl(pngUrl('SHOT'))] },
    { role: 'assistant', text: variantPlan },   // raw model text, not the parsed reply
  ]);

  const entry = await controller.send('and how are you?');
  assert.strictEqual(entry.chatOnly, true);
  assert.strictEqual(entry.reply, chatOnlyReply);
  assert.strictEqual(controller.history.length, 4);
  assert.deepStrictEqual(controller.history[3], { role: 'assistant', text: chatOnlyReply });
});

test('system prompt carries the dynamic working-image suffix after the verbatim prompt', async () => {
  const client = makeClient(chatOnlyReply);
  const { controller } = makeController(client);
  await controller.send('hi');
  assert.ok(client.calls[0].system.startsWith(PROMPT_ASSET.head));   // verbatim asset head, nothing prepended
  assert.ok(client.calls[0].system.includes('Current working image: 800x600 px.'));
});

test('system prompt appends the §10 editor-settings block inside the op list (browser profile)', async () => {
  const client = makeClient(chatOnlyReply);
  const { controller } = makeController(client);
  await controller.send('hi');
  const sys = client.calls[0].system;
  assert.ok(sys.includes('- {"op":"theme","mode":"light"|"dark"} — switch the editor between light and dark'));
  assert.ok(sys.includes('never invent or suggest a new address'));
  // Block sits after the frame line and before the chat-only paragraph.
  assert.ok(sys.indexOf('{"op":"frame"') < sys.indexOf('{"op":"theme"'));
  assert.ok(sys.indexOf('{"op":"theme"') < sys.indexOf('If the user is only chatting'));
});

test('a turn whose edits are refused (a viewer\'s, contracts/pair §6b) runs none of its plan and says why', async () => {
  const { controller, calls, exported } = makeController(makeClient(variantPlan));
  const entry = await controller.send('make variants', { refuseEdits: 'You joined as a viewer.' });
  assert.strictEqual(entry.reply, 'Two takes for you.', 'the answer still shows');
  assert.deepStrictEqual(entry.results, []);
  assert.deepStrictEqual(exported, [], 'no variant was exported');
  assert.deepStrictEqual(calls.filter((c) => ['rotateLeft', 'crop', 'apply', 'load'].includes(c[0])), [], 'no op ran');
  assert.ok(entry.warnings.includes('You joined as a viewer.'), 'the reason joins the reply');
  const replayed = JSON.parse(controller.history.at(-1).text);
  assert.deepStrictEqual([replayed.actions, replayed.variants], [[], []], 'the model is replayed no plan, so it never builds on edits not made');
  assert.equal(replayed.reply, '[Not applied: You joined as a viewer.] My reply, none of it done: Two takes for you.', 'the fact leads, or the model trusts its own words');
});

// §3.0 one round per turn: nothing follows the reply, and no client runs the withdrawn §3.1
// refinement or §3.2 correction rounds.
test('a layout plan issues EXACTLY ONE model round — nothing follows the reply', async () => {
  const lines = Array.from({ length: 17 }, (_, i) => ({
    points: [{ x: 10 + i, y: 10 }, { x: 90 + i, y: 12 }, { x: 88 + i, y: 100 }],
    color: '#ff0000',
  }));
  const client = makeClient([JSON.stringify({
    version: 1, reply: 'Outlined all seventeen.', actions: [{ op: 'layout', lines }],
  })]);
  const { controller, stencil } = makeController(client);
  let drawn = [];
  stencil.setLines = (ls) => { drawn = ls; };
  Object.defineProperty(stencil, 'lines', { get: () => drawn });
  const entry = await controller.send('outline everything');
  // ONE round. Seventeen lines used to mean seventeen more.
  assert.strictEqual(client.calls.length, 1, 'the plan turn, and only the plan turn');
  assert.strictEqual(entry.reply, 'Outlined all seventeen.');
  assert.strictEqual(drawn.length, 17, 'the model\'s traced lines ARE the result');
  // No note about sharpening or self-checks can ever ride the reply.
  assert.deepStrictEqual(entry.warnings, []);
  assert.ok(!/sharpen|self-check|correction/i.test(JSON.stringify(entry)));
  // …and nothing keeps running: a later tick issues no further calls.
  await new Promise((r) => setTimeout(r, 20));
  assert.strictEqual(client.calls.length, 1, 'still one — nothing runs in the background');
});

test('a layout turn is one round: the edge-map attachment stays, and no sharpening pass follows', async () => {
  const mod = await import('../../../js/llm/chat/controller.js');
  // §7's own attachments STAY — the working-image snapshot and its edge map are what
  // the main turn sends, and they are not part of the withdrawn passes.
  assert.strictEqual(typeof mod.EDGE_MAP_SENTENCE, 'string');
  assert.match(mod.EDGE_MAP_SENTENCE, /edge-map render of the working image/);
  assert.strictEqual(typeof mod.contourDataUrl, 'function');
  const turn = makeController(makeClient([JSON.stringify({ version: 1, reply: 'Done.',
    actions: [{ op: 'layout', lines: [{ points: [{ x: 1, y: 1 }, { x: 9, y: 9 }] }] }] })]));
  turn.stencil.setLines = () => {};
  const entry = await turn.controller.send('outline it');
  assert.ok(!/could not be sharpened/.test(JSON.stringify(entry)), 'no sharpening note can be produced');
});
