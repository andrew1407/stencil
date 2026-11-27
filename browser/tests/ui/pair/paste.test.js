// A Paste button's fill (ui/pair/copyText.js pasteText): the clipboard's code goes in less its ASCII white
// space, a line-wrapped one whole, and an empty or unreadable clipboard says why with the field focused for a paste by hand.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { pasteText } from '../../../js/ui/pair/copyText.js';

const field = () => {
  const f = { value: '', focused: 0, inputs: 0 };
  f.focus = () => { f.focused += 1; };
  f.dispatchEvent = (e) => { if (e.type === 'input' && e.bubbles) f.inputs += 1; };
  return f;
};
const withClipboard = async (readText, body) => {
  const had = Object.getOwnPropertyDescriptor(globalThis, 'navigator');
  Object.defineProperty(globalThis, 'navigator', { value: { clipboard: { readText } }, configurable: true });
  try { await body(); } finally { if (had) Object.defineProperty(globalThis, 'navigator', had); else delete globalThis.navigator; }
};

test('the clipboard\'s code goes in trimmed, with an input event for the gate beside it', () => withClipboard(async () => '  STENCIL-INVITE-1:abc \n', async () => {
  const f = field();
  assert.equal(await pasteText(f), '');
  assert.equal(f.value, 'STENCIL-INVITE-1:abc');
  assert.equal(f.inputs, 1);
  assert.equal(f.focused, 1);
}));

test('a code wrapped over lines, indented or spaced by a mail client, arrives whole', async () => {
  const code = 'STENCIL-ANSWER-1:AAECAwQFBgcICQoLDA0ODw';
  for (const pasted of [`${code.slice(0, 20)}\n${code.slice(20)}`, `${code.slice(0, 20)}\r\n  ${code.slice(20, 30)}\r\n\t${code.slice(30)}\n`,
    ` ${code.slice(0, 9)} ${code.slice(9)} `]) {
    await withClipboard(async () => pasted, async () => {
      const f = field();
      assert.equal(await pasteText(f), '');
      assert.equal(f.value, code);
    });
  }
});

test('only the white space a decoder strips goes: any other character stays for it to refuse', () => withClipboard(async () => 'STENCIL\u00a0INVITE\u200b-1', async () => {
  const f = field();
  await pasteText(f);
  assert.equal(f.value, 'STENCIL\u00a0INVITE\u200b-1');
}));

test('an empty clipboard and a refused read each say why, leaving the field as it was', async () => {
  await withClipboard(async () => '   ', async () => {
    const f = field();
    f.value = 'kept';
    assert.match(await pasteText(f), /holds no text/);
    assert.equal(f.value, 'kept');
    assert.equal(f.inputs, 0);
  });
  await withClipboard(async () => { throw new Error('denied'); }, async () => {
    const f = field();
    assert.match(await pasteText(f), /would not read the clipboard/);
    assert.equal(f.focused, 1);
  });
});
