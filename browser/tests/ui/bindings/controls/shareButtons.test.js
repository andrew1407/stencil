// The top bar's two menu buttons (js/ui/bindings/controls/shareButton.js, projectNameCopy.js): a click acts at once —
// share the picture, copy the project's name — and a right-click opens the button's own menu instead of the
// native one. A project with nothing to offer opens no menu.
import test from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../../helpers/dom.js';
import { installDustDom, rect } from '../../../helpers/dustRig.js';
import { until, flush } from '../../../helpers/timers.js';

const notices = [];
const dust = installDustDom({
  docOpts: { autoCreateById: true },
  globals: { window: { innerWidth: 1200, innerHeight: 800, addEventListener() {}, removeEventListener() {}, dispatchEvent() {} },
    location: { href: 'https://app.example/stencil/' } },
});
const { doc } = dust;
doc.getElementById('notify-balloon').notify = (m, kind) => notices.push([m, kind]);
doc.createElement = (tag) => {
  const el = createStubElement(tag, {
    focus() {}, getBoundingClientRect: () => rect(100, 100, 160, 30),
    querySelector: () => el.children.find((c) => c.tagName === 'BUTTON') ?? null,
    contains: (t) => t === el || el.children.includes(t),
  });
  return el;
};
const copied = [];
Object.defineProperty(globalThis, 'navigator', { configurable: true,
  value: { clipboard: { writeText: async (s) => { copied.push(s); } } } });

const { wireShareButton } = await import('../../../../js/ui/bindings/controls/shareButton.js');
const { wireProjectNameCopy } = await import('../../../../js/ui/bindings/controls/projectNameCopy.js');

const menus = () => doc.body.children.filter((c) => c.classes?.has('project-menu'));
const closeAll = () => { for (const m of menus()) m.remove(); };
const rightClick = (btn) => {
  const ev = { clientX: 40, clientY: 12, prevented: false, stopped: false,
    preventDefault() { ev.prevented = true; }, stopPropagation() { ev.stopped = true; } };
  btn.dispatch('contextmenu', ev);
  return ev;
};
const button = () => createStubElement('button', { getBoundingClientRect: () => rect(20, 0, 32, 32) });
const openProject = (extra = {}) => ({
  image: {}, imageBaseName: 'cat', imageSource: 'https://cdn.example/cat.png', activeProjectId: 'p1',
  remoteLink: { address: 'https://srv.example', remoteId: 'r1' },
  storage: { store: { getMeta: () => ({ name: 'Cat' }) } }, ...extra,
});

test('the share button: a click shares the picture; a right-click opens Image › and the links', () => {
  closeAll();
  const shared = [];
  const btn = button();
  wireShareButton(openProject({ export: { shareImage: () => shared.push('picture') } }), btn);
  btn.dispatch('click', {});
  assert.deepEqual(shared, ['picture']);
  const ev = rightClick(btn);
  assert.deepEqual([ev.prevented, ev.stopped], [true, true], 'the native menu stays away and the page hears nothing');
  assert.equal(menus().length, 1);
  assert.equal(menus()[0].children.length, 4, 'Image ›, then the project, picture and server links');
  assert.doesNotThrow(() => wireShareButton({}, null), 'no button, nothing wired');
});

test('the share button over a blank, unsaved editor offers no menu, and keeps the native one away', () => {
  closeAll();
  const btn = button();
  wireShareButton({ image: null, storage: { store: { getMeta: () => null } } }, btn);
  assert.equal(rightClick(btn).prevented, true);
  assert.equal(menus().length, 0, 'no picture and no link: nothing to open');
});

test('the copy button: a click copies the open project\'s name; a right-click lists the name, then each link', async () => {
  closeAll();
  const btn = button();
  const root = { querySelector: (sel) => (sel === '#project-name-copy-btn' ? btn : null) };
  wireProjectNameCopy(openProject(), root);
  let stopped = false;
  btn.dispatch('click', { stopPropagation: () => { stopped = true; } });
  assert.ok(stopped, 'the click is the button\'s alone');
  await until(() => notices.length, 'the copy notice');
  assert.deepEqual([copied, notices.at(-1)], [['Cat'], ['Project name copied', 'ok']]);
  assert.equal(rightClick(btn).prevented, true);
  assert.equal(menus().length, 1);
  assert.equal(menus()[0].children.length, 4, 'the name, then the project, picture and server links');
  assert.doesNotThrow(() => wireProjectNameCopy(openProject(), { querySelector: () => null }), 'no button, nothing wired');
});

test('the copy button on a project with no name copies nothing', async () => {
  closeAll();
  copied.length = 0;
  notices.length = 0;
  const btn = button();
  wireProjectNameCopy({ storage: { store: { getMeta: () => null } } }, { querySelector: () => btn });
  btn.dispatch('click', { stopPropagation() {} });
  await flush();
  assert.deepEqual([copied, notices], [[], []]);
});
