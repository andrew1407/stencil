// The Image links window (js/ui/meta/linksModal.js). Its Open buttons: the field's text came from a server record or
// a project file, so only an http(s) address is handed to window.open. Its fields: an open shows the picture's links,
// an edit commits trimmed (empty is no link) and saves, Remove empties the field and the link, and a change made
// elsewhere while it is open shows at once.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const opened = [];
const heard = {};   // the window's listeners, by event
const notes = [];
const doc = installDom({}, {
  window: { matchMedia: () => ({ matches: true }), innerWidth: 1000, innerHeight: 800,
    addEventListener: (type, fn) => { (heard[type] ??= []).push(fn); }, removeEventListener() {}, open: (...args) => opened.push(args) },
  matchMedia: () => ({ matches: true }),
});
const box = createStubElement('div', {
  getBoundingClientRect: () => ({ left: 0, top: 0, width: 200, height: 100, right: 200, bottom: 100 }) });
doc.register('links-modal-overlay', createStubElement('div', { querySelector: (sel) => (sel === '.app-modal' ? box : null) }));
doc.register('notify-balloon', createStubElement('div', { notify: (m, kind) => notes.push([m, kind]) }));
for (const id of ['btn', 'close', 'source-open', 'source-clear', 'resource-open', 'resource-clear']) doc.register(`links-${id}`, createStubElement('button'));
const source = doc.register('links-source', createStubElement('input'));
const resource = doc.register('links-resource', createStubElement('input'));

const { StencilLinksModal } = await import('../../../js/ui/meta/linksModal.js');
const { EVENTS } = await import('../../../js/eventBus/appBus.js');
const app = { image: {}, imageSource: 'https://cdn.example/cat.png', imageResource: null, saves: 0, storage: { saveSoon: () => { app.saves += 1; } } };
new StencilLinksModal().wire(app);
const overlay = doc.getElementById('links-modal-overlay');

test('Open hands a web address to a new tab, and nothing else', () => {
  for (const bad of ['javascript:alert(1)', 'data:text/html,<script>1</script>', 'file:///etc/hosts', 'example.com/a.png', ' ']) {
    source.value = bad;
    doc.getElementById('links-source-open').dispatch('click');
  }
  assert.deepEqual(opened, [], 'no non-web text reached window.open');
  assert.equal(notes.length, 5);
  assert.ok(notes.every(([, kind]) => kind === 'fail'));
  resource.value = ' HTTPS://example.com/page ';
  doc.getElementById('links-resource-open').dispatch('click');
  assert.deepEqual(opened, [['HTTPS://example.com/page', '_blank', 'noopener']]);
});

test('an open shows the picture\'s links; a change made elsewhere while open shows at once', () => {
  overlay.__stencilModal.open();
  assert.deepEqual([source.value, resource.value], ['https://cdn.example/cat.png', '']);
  app.imageResource = 'https://example.com/gallery';
  for (const fn of heard[EVENTS.registryChanged]) fn({});
  assert.equal(resource.value, 'https://example.com/gallery');
  overlay.__stencilModal.close();
});

test('an edit commits trimmed, an emptied field is no link, and each saves', () => {
  app.saves = 0;
  source.value = '  https://cdn.example/dog.png  ';
  source.dispatch('change');
  resource.value = '   ';
  resource.dispatch('change');
  assert.deepEqual([app.imageSource, app.imageResource, app.saves], ['https://cdn.example/dog.png', null, 2]);
});

test('Remove empties the field and the link, saves, and says so', () => {
  app.saves = 0;
  notes.length = 0;
  source.value = 'https://cdn.example/dog.png';
  doc.getElementById('links-source-clear').dispatch('click');
  assert.deepEqual([source.value, app.imageSource, app.saves, notes], ['', null, 1, [['Link removed', 'ok']]]);
});
