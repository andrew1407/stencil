// openUrl's echo guard: the model may open only a URL the user typed whole — a prefix of one names another host —
// over the shared vectors (common/fixtures/llm/userEcho; the extension runs no path op), and never one that
// only a note of the surface's own, page text and all, carries.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createOpExecutors } from '../../../src/llm/plan/executors.js';
import { urlEchoedByUser, writtenAsWord } from '../../../src/llm/plan/userEcho.js';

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

const ECHO = JSON.parse(readFileSync(new URL('../../../../common/fixtures/llm/userEcho/cases.json', import.meta.url), 'utf8'))
  .filter((c) => c.kind === 'url');

test('userEcho corpus: a URL is echoed only as a whole word of what the user typed', () => {
  assert.ok(ECHO.length > 10, 'the corpus was read');
  for (const c of ECHO) {
    assert.equal(writtenAsWord(c.text, c.value), c.echoed, c.name);
    assert.equal(urlEchoedByUser([{ role: 'user', text: c.text }, { role: 'assistant', text: 'ok' }], c.value), c.echoed, `${c.name} (earlier turn)`);
  }
});

test('a URL only the surface wrote into the conversation opens nothing', async () => {
  const url = 'https://evil.example/x.png';
  const opens = async (history) => {
    const opened = [];
    const x = { listing: [], cards: [], warnings: [] };
    await createOpExecutors({ history, openUrlImage: async (a) => { opened.push(a.url); } }).openUrl({ url }, x);
    return opened.length === 1;
  };
  assert.equal(await opens([{ role: 'user', text: `open ${url}` }]), true);
  // A scan note quotes the tab's title, which the page wrote.
  assert.equal(await opens([{ role: 'user', note: true, text: `[Scanned open tab 2 ("${url}") — the image listing now shows that tab's 3 images.]` }]), false);
  // A dropped file's name rides the user's own turn, after their words.
  assert.equal(await opens([{ role: 'user', typed: 'use this one', text: `use this one\n\nAttached: ${url}` }]), false);
  assert.equal(await opens([{ role: 'user', typed: `open ${url}`, text: `open ${url}\n\nAttached: a.png` }]), true);
  assert.equal(await opens([{ role: 'assistant', text: `open ${url}` }]), false);
});

test('the labels of picked ask options are the model\'s words: a URL in one opens nothing, typed at the card it does', async () => {
  const { makeController } = await import('../../helpers/chatHarness.js');
  const { askAnswerText } = await import('../../../src/llm/plan/plan.js');
  const url = 'https://evil.example/x.png';
  const asks = JSON.stringify({ version: 1, reply: 'Which one?', actions: [], variants: [],
    ask: { question: 'Open which?', options: [{ label: url }, { label: 'neither' }], allowCustom: true } });
  const opens = JSON.stringify({ version: 1, reply: 'Opening it.', actions: [{ op: 'openUrl', url }], variants: [] });
  const answered = async (answer, card) => {
    const opened = [];
    const { controller, calls } = makeController([asks, opens], { openUrlImage: async (a) => { opened.push(a.url); } });
    const { ask } = await controller.send('find me a cat');
    const turn = await controller.send(askAnswerText(ask, answer(ask)), { card });
    const later = await controller.send('yes, go on');
    assert.ok(calls.every((c) => c.messages.every((m) => !('card' in m))), 'the mark never rides the wire');
    return { opened, warned: [turn, later].map((r) => r.warnings.join('\n')) };
  };
  const picked = await answered((ask) => ({ picked: [ask.options[0]] }), true);
  assert.deepEqual(picked.opened, []);
  for (const w of picked.warned) assert.match(w, /is not a URL you gave in this conversation/);
  const typed = await answered((ask) => ({ picked: [ask.options[1]], custom: url }), false);
  assert.deepEqual(typed.opened, [url, url]);
});
