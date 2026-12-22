// options/appearance.js's accent picker in the options rig: like every enhanced select, a press
// dragged past the slop opens the list and the release over a preset picks it.
import { test, before, after, mock } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../helpers/popupRig.js';

let rig, trigger, menu;
const set = [];
const previews = [];

// The picker's rests and flood polls run on a mocked clock the cases advance: no case waits on real time.
before(async () => {
  mock.timers.enable({ apis: ['setTimeout'] });
  rig = installPopupRig({ page: 'src/options/options.html' });
  rig.win.StencilAccent = {
    list: [{ key: 'violet', label: 'Violet', hex: '#7c3aed' }, { key: 'pink', label: 'Pink', hex: '#ec4899' }],
    get: () => 'violet', set: (key) => { set.push(key); return key; }, inkOn: () => '#fff',
    previewAccent: (key) => previews.push(key), endAccentPreview: () => previews.push('end'),
  };
  const mount = rig.byId('accent');
  trigger = mount.querySelector('.accent-dd-trigger');
  menu = mount.querySelector('.accent-dd-menu');
  menu.hidden = true;
  menu.querySelectorAll = (sel) => (sel === '.accent-dd-opt' ? menu.children : []);
  await import('../../src/options/appearance.js');
});
after(() => { mock.timers.tick(200); mock.timers.reset(); rig.restore(); });   // the preview's flood polls settle

test('press, drag and release over a preset picks that accent and closes the list', () => {
  trigger.fire('pointerdown', { button: 0, isPrimary: true, pointerType: 'mouse', pointerId: 7, clientX: 10, clientY: 10 });
  rig.win.fire('pointermove', { pointerId: 7, clientX: 10, clientY: 40 });
  assert.equal(menu.hidden, false, 'the drag opened it');
  menu.rect = { left: 0, top: 30, right: 100, bottom: 90, width: 100, height: 60 };
  menu.children.forEach((li, i) => { li.rect = { left: 0, top: 30 + i * 30, right: 100, bottom: 60 + i * 30, width: 100, height: 30 }; });
  rig.win.fire('pointermove', { pointerId: 7, clientX: 20, clientY: 75 });
  rig.win.fire('pointerup', { type: 'pointerup', pointerId: 7, clientX: 20, clientY: 75 });
  assert.deepEqual(set, ['pink']);
  assert.equal(menu.hidden, true);
  mock.timers.tick(0);   // the release's swallowed click lapses, as the next turn would
});

// Its trigger is a full-width field, so the motes pour out of the SAME caret point showMenu aims at,
// never the label's middle, and go back into it.
test('the picker\'s list forms from its trigger\'s caret and leaves into it', async () => {
  const { menuDustPoint } = await import('../../src/lib/control/dropdownMenu.js');
  const { SURFACE_SPREAD } = await import('../../src/lib/motion.js');
  globalThis.requestAnimationFrame = () => 0;
  trigger.rect = { left: 20, top: 20, right: 320, bottom: 48, width: 300, height: 28 };
  menu.getBoundingClientRect = () => (menu.hidden ? { width: 0, height: 0, left: 0, top: 0 } : { left: 20, top: 50, right: 320, bottom: 170, width: 300, height: 120 });
  const cloud = (kind) => [...new Set(rig.doc.body.children)].filter((c) => (c.className || '').includes(kind)).at(-1)?.__cloud;
  const aimed = (c, p) => c && c.motes.length > 50 && c.motes.every((m) =>
    Math.abs(m.x + m.dx - p.x) <= SURFACE_SPREAD / 2 + 1 && Math.abs(m.y + m.dy - p.y) <= SURFACE_SPREAD / 2 + 1);
  const caret = menuDustPoint(trigger);
  trigger.fire('click');
  assert.equal(menu.hidden, false);
  assert.ok(aimed(cloud('dust-forming'), caret), 'formed from the caret');
  trigger.fire('click');
  assert.equal(menu.hidden, true);
  assert.ok(aimed(cloud('dust-leaving'), caret), 'and back into it');
});

// As the logo menu: resting on a row previews that colour and marks that row alone; closing floods back.
test('resting on a preset previews it and marks it alone, and closing ends the preview', async () => {
  mock.timers.tick(150);   // the earlier pick's flood settles first
  trigger.fire('click');
  const [violet, pink] = menu.children;
  pink.fire('pointerenter');
  mock.timers.tick(320);
  assert.deepEqual(previews.filter((k) => k !== 'end'), ['pink']);
  assert.equal(pink.getAttribute('aria-selected'), 'true');
  assert.equal(violet.getAttribute('aria-selected'), 'false', 'the committed row gives up its mark to the preview');
  trigger.fire('click');
  assert.equal(previews.at(-1), 'end');
  assert.equal(violet.getAttribute('aria-selected'), 'true', 'closed, the committed row is marked again');
});
