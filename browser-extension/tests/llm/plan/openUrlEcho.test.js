// openUrl's echo guard: the model may open only a URL the user typed whole — a prefix of one names another host.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createOpExecutors } from '../../../src/llm/plan/executors.js';

const run = async (userText, url) => {
  const opened = [];
  const ex = createOpExecutors({
    history: [{ role: 'user', text: userText }],
    openUrlImage: async (a) => { opened.push(a.url); },
  });
  const x = { listing: [], cards: [], warnings: [] };
  await ex.openUrl({ url }, x);
  return { opened, ok: x.cards[0].ok };
};

test('a URL the user typed whole opens, brackets and punctuation aside', async () => {
  assert.deepEqual(await run('open https://example.com/a.png please', 'https://example.com/a.png'),
    { opened: ['https://example.com/a.png'], ok: true });
  assert.equal((await run('see (https://example.com/a.png).', 'https://example.com/a.png')).ok, true);
});

test('a prefix of a typed URL is refused', async () => {
  assert.deepEqual(await run('open https://example.com/a.png', 'https://example.co'), { opened: [], ok: false });
  assert.deepEqual(await run('open https://example.com/a.png', 'https://example.com/a'), { opened: [], ok: false });
});
