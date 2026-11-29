import { test } from 'node:test';
import assert from 'node:assert/strict';
import { editHandlers } from '../../../js/console/shell/handlersEdit.js';

const rig = () => {
  const stencil = { pageFit: 'crop', pageAnchor: 'center' };
  return { stencil, h: editHandlers({ app: {}, stencil }) };
};

test('/fit bare lists the fits and the anchors', () => {
  const lines = rig().h.fit('');
  assert.equal(lines[0], 'page fit: crop');
  assert.match(lines[1], /^fits: crop fitPortrait fitLandscape placePortrait placeLandscape$/);
  assert.match(lines[2], /bottomLeft/);
});

test('/fit sets mode and anchor, any case; an omitted anchor keeps the current', () => {
  const { stencil, h } = rig();
  assert.equal(h.fit('PLACEportrait bottomleft'), 'page fit set to placePortrait at bottomLeft');
  assert.equal(stencil.pageAnchor, 'bottomLeft');
  assert.equal(h.fit('fitLandscape'), 'page fit set to fitLandscape');
  assert.equal(stencil.pageAnchor, 'bottomLeft');
});

test('/fit refuses an unknown fit or anchor and changes nothing', () => {
  const { stencil, h } = rig();
  assert.throws(() => h.fit('stretch'), /unknown page fit 'stretch'/);
  assert.throws(() => h.fit('placePortrait nowhere'), /unknown page fit/);
  assert.deepEqual(stencil, { pageFit: 'crop', pageAnchor: 'center' });
});
