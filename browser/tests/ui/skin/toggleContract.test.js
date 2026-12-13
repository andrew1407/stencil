// The contract every skin's toggle keeps (js/ui/skin/session.js under each js/ui/<skin>/toggle.js), as one table over
// ui/skin/load.js's SKIN_NAMES: on, <html> carries the skin's stamp (and the still stamp exactly when its interface
// stands still), the session reports it and the skin is stored for the next launch; another skin worn takes the page
// (one at a time); off, both stamps go and the store forgets it. What a skin sets beyond that — its look, its mark,
// its scene — stays in tests/ui/<skin>/toggle.test.js.
import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { installSkinPage, themedApp } from '../../helpers/skinToggleRig.js';

let doc, store;
beforeEach(() => ({ doc, store } = installSkinPage({ theme: 'light' })));

const { SKIN_NAMES, loadSkin } = await import('../../../js/ui/skin/load.js');
const { SKIN_ATTR, STILL_ATTR } = await import('../../../js/ui/skin/session.js');
const { SKIN_STORAGE_KEY } = await import('../../../js/ui/skin/stored.js');
const { reloadMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');

// The skins whose interface stands still (their SkinSpec `still`), each named so a change is a decision.
const STILL = ['webcore', 'aqua'];
const QUIET = { scene: false, flood: false };

test('the table covers every skin load.js can fetch', () => {
  assert.deepEqual([...SKIN_NAMES].sort(), ['aqua', 'creed', 'destiny', 'feelstencil', 'playstencil', 'retrowave', 'vice', 'webcore']);
  for (const name of STILL) assert.ok(SKIN_NAMES.includes(name), `${name} is a skin`);
});

for (const name of SKIN_NAMES) {
  test(`${name}: on stamps, reports and stores it; another skin takes the page; off unstamps and forgets it`, async () => {
    reloadMotionPrefs();
    const app = themedApp(doc);
    const root = doc.documentElement;
    const skin = await loadSkin(name, doc);
    assert.equal(skin.name, name);
    assert.equal(await skin.toggle(app, doc, QUIET), true, 'a toggle from off leaves it on');
    assert.equal(skin.active(doc), true);
    assert.equal(root.getAttribute(SKIN_ATTR), name, 'the page is stamped');
    assert.equal(root.hasAttribute(STILL_ATTR), STILL.includes(name), 'the still stamp follows its interface');
    assert.equal(store.get(SKIN_STORAGE_KEY), name, 'stored for the next launch');

    const other = await loadSkin(SKIN_NAMES.find((n) => n !== name), doc);
    assert.equal(await other.toggle(app, doc, QUIET), true);
    assert.equal(skin.active(doc), false, 'one skin at a time');
    assert.equal(root.getAttribute(SKIN_ATTR), other.name);
    assert.equal(await other.toggle(app, doc, QUIET), false);

    assert.equal(await skin.toggle(app, doc, QUIET), true);
    assert.equal(await skin.toggle(app, doc, QUIET), false, 'a toggle from on leaves it off');
    assert.equal(skin.active(doc), false);
    assert.equal(root.hasAttribute(SKIN_ATTR), false, 'the stamp goes');
    assert.equal(root.hasAttribute(STILL_ATTR), false, 'and the still one with it');
    assert.equal(store.has(SKIN_STORAGE_KEY), false, 'off forgets it');
  });
}
