// The chat controller carries a reply's §6.6 pictures to the panel and never into the history
// (llm-chat.md §14.4): the next turn replays the assistant's text alone.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { LISTING, makeController } from '../helpers/chatHarness.js';
import { createChatController } from '../../src/llm/chatController.js';

const PNG = { mediaType: 'image/png', data: 'iVBORw0KGgo=' };
const reply = (text) => JSON.stringify({ version: 1, reply: text, actions: [], variants: [] });

// A client whose chatReply hands back pictures; the calls record what each turn replayed.
const picturedClient = (replies) => {
  const calls = [];
  const client = {
    chat: async () => { throw new Error('chatReply is preferred'); },
    chatReply: async ({ messages }) => {
      calls.push(JSON.parse(JSON.stringify(messages)));
      return replies[Math.min(calls.length - 1, replies.length - 1)];
    },
  };
  return { calls, client };
};

const controllerOver = (client) => createChatController({ getClient: () => client, getListing: () => LISTING });

test('a reply\'s pictures and dropped count ride the turn result', async () => {
  const { client } = picturedClient([{ text: reply('Here it is.'), images: [PNG], dropped: 2 }]);
  const result = await controllerOver(client).send('draw a cat');
  assert.equal(result.reply, 'Here it is.');
  assert.deepEqual(result.images, [PNG]);
  assert.equal(result.dropped, 2);
});

test('the history keeps the assistant\'s raw text only — its pictures are never replayed', async () => {
  const { calls, client } = picturedClient([{ text: reply('one'), images: [PNG, PNG], dropped: 0 }]);
  const c = controllerOver(client);
  await c.send('first');
  await c.send('second');
  const assistant = c.history.filter((m) => m.role === 'assistant');
  assert.equal(assistant.length, 2);
  assert.ok(assistant.every((m) => !('images' in m)), 'no assistant turn holds images');
  const replayed = calls[1].find((m) => m.role === 'assistant');
  assert.deepEqual(replayed, { role: 'assistant', text: reply('one') });
});

test('a text-only client still answers with no pictures', async () => {
  const { controller } = makeController([reply('plain')]);
  const result = await controller.send('hi');
  assert.deepEqual(result.images, []);
  assert.equal(result.dropped, 0);
});

test('a continuation round carries its own pictures', async () => {
  const attach = JSON.stringify({ version: 1, reply: 'Looking.', actions: [{ op: 'attach', images: [0] }], variants: [] });
  const { client } = picturedClient([{ text: attach, images: [], dropped: 0 }, { text: reply('Done.'), images: [PNG], dropped: 1 }]);
  const c = createChatController({
    getClient: () => client, getListing: () => LISTING,
    attachImage: async () => ({ mediaType: 'image/png', data: 'AA' }),
  });
  const result = await c.send('look');
  assert.deepEqual(result.images, []);
  assert.deepEqual(result.continuation.images, [PNG]);
  assert.equal(result.continuation.dropped, 1);
});
