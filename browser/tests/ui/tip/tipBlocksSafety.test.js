// A tooltip is built from one composed title, and a title carries what the user and other machines wrote — a
// project's name, a server's address, a guest's name. Every block kind js/ui/tip/content.js renders prints it as text.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { parseTip, renderTip } from '../../../js/ui/tip/content.js';

const HOSTILE = '<img src=x onerror=alert(1)>';
const ESCAPED = '&lt;img src=x onerror=alert(1)&gt;';

// [block kind, the title that places the hostile string in it, the element that must hold it]
const BLOCKS = [
  ['text', `Open\n${HOSTILE}`, `<div class="tip-line">${ESCAPED}</div>`],
  ['text', `Shared server project — ${HOSTILE}`, `<div class="tip-hint">${ESCAPED}</div>`],
  ['hint', 'Open\n(<img src=x>)', '<div class="tip-hint">&lt;img src=x&gt;</div>'],
  ['hint', `Open · ${HOSTILE}`, `<div class="tip-hint">${ESCAPED}</div>`],
  ['bullet', `Open\n• ${HOSTILE}`, `<li>${ESCAPED}</li>`],
  ['bullet', `Open\none · ${HOSTILE}`, `<li>${ESCAPED}</li>`],
  ['row', `Open\n${HOSTILE} — what it is`, `<span class="tip-term">${ESCAPED}</span>`],
  ['row', `Open\nName — ${HOSTILE}`, `<span class="tip-desc">${ESCAPED}</span>`],
  ['note', `Open\n— ${HOSTILE}`, `<div class="tip-note">${ESCAPED}</div>`],
  ['status', `Open\n◉ ${HOSTILE}`, `<div class="tip-status">${ESCAPED}</div>`],
];

for (const [kind, title, want] of BLOCKS) {
  test(`a ${kind} block prints markup as text: ${JSON.stringify(title)}`, () => {
    assert.ok(parseTip(title).blocks.some((b) => b.kind === kind), `the title makes a ${kind} block`);
    const html = renderTip(title, false);
    assert.ok(!html.includes('<img'), 'no element is made from the title');
    assert.ok(html.includes(want), html);
  });
}

test('quotes and ampersands are escaped in every block, and a keycap prints its key as text', () => {
  const html = renderTip('Open\n"a" & \'b\' — "c" & \'d\'\n• "e"\n— "f"', false);
  assert.ok(!/["'](?![^<]*>)/.test(html.replace(/<[^>]*>/g, '')), 'no raw quote is left in the text');
  assert.equal(html.match(/&quot;/g).length, 8);
  assert.equal(html.match(/&#39;/g).length, 4);
  assert.equal(html.match(/&amp;/g).length, 2);
  const keys = renderTip('Open (Alt+<)', false);
  assert.ok(!/<kbd[^>]*><<\/kbd>/.test(keys), 'a key that is a bracket is escaped too');
});
