// The Open-Image window's URL tab (js/ui/openImage/sources/url.js): Preview is offered for a whole URL the fetch
// guard would let out, and for nothing else — a half-typed address or another scheme never starts a fetch.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { FETCHABLE_SCHEMES, isFetchable } from '../../../js/net/fetchGuard.js';

const toasts = [];
const doc = installDom();
doc.register('notify-balloon', createStubElement('div', { notify: (msg, kind) => toasts.push([msg, kind]) }));
const { isPreviewableUrl, StencilOiUrlSource } = await import('../../../js/ui/openImage/sources/url.js');

// [what the field holds, whether Preview takes it]
const ADDRESSES = [
  ['https://example.com/a.png', true],
  ['http://example.com/a.png', true],
  ['HTTPS://EXAMPLE.COM/A.PNG', true],
  ['data:image/png;base64,AA==', true],
  ['blob:https://example.com/6f1c', true],
  ['', false],
  [null, false],
  ['https:', false],
  ['https://', false],
  ['example.com/a.png', false],
  ['//example.com/a.png', false],
  ['file:///etc/hosts', false],
  ['javascript:alert(1)', false],
  ['ftp://example.com/a.png', false],
  ['chrome://settings', false],
  ['stencil://open?url=https://example.com', false],
];

for (const [value, ok] of ADDRESSES) {
  test(`${JSON.stringify(value)} ${ok ? 'can be previewed' : 'is not previewed'}`, () => {
    assert.equal(isPreviewableUrl(value), ok);
    if (ok) assert.ok(isFetchable(value), 'and the fetch guard lets the same address out');
  });
}

test('the schemes Preview takes are the fetch guard\'s own list', () => {
  for (const scheme of FETCHABLE_SCHEMES) assert.equal(isPreviewableUrl(`${scheme}//host.example/x`), true, scheme);
});

// The tab over a stub of its three nodes; `emit` is the element's own, recorded.
const tab = () => {
  const field = createStubElement('input'), preview = createStubElement('button');
  const source = new StencilOiUrlSource();
  const events = [];
  source.$ = (id) => (id === 'open-image-url' ? field : preview);
  source.emit = (type, detail) => events.push([type, detail]);
  source.wire();
  const type = (text) => { field.value = text; field.dispatch('input'); };
  return { field, preview, events, type, source };
};

test('typing gates the button and retires the preview; Enter and the button ask for one', () => {
  toasts.length = 0;
  const { field, preview, events, type } = tab();
  type('  https://exa');
  assert.equal(preview.disabled, false, 'a whole URL, whatever it names');
  type('file:///etc/hosts');
  assert.equal(preview.disabled, true);
  assert.deepEqual(events.at(-1), ['source-change', { kind: 'url', url: 'file:///etc/hosts' }]);
  let prevented = 0;
  field.dispatch('keydown', { key: 'Enter', preventDefault() { prevented += 1; } });
  assert.deepEqual(toasts, [['Enter a valid image or video URL (http/https or data:).', 'fail']]);
  assert.ok(!events.some(([name]) => name === 'preview-request'), 'a refused address asks for nothing');
  type(' https://example.com/a.png ');
  field.dispatch('keydown', { key: 'Enter', preventDefault() { prevented += 1; } });
  preview.dispatch('click');
  field.dispatch('keydown', { key: 'a', preventDefault() { prevented += 1; } });
  assert.deepEqual(events.filter(([name]) => name === 'preview-request'),
    [['preview-request', { url: 'https://example.com/a.png' }], ['preview-request', { url: 'https://example.com/a.png' }]]);
  assert.equal(prevented, 2, 'only Enter is taken from the field');
});

test('reset empties the field and puts Preview away', () => {
  const { field, preview, type, source } = tab();
  type('https://example.com/a.png');
  source.reset();
  assert.deepEqual([field.value, preview.disabled], ['', true]);
});
