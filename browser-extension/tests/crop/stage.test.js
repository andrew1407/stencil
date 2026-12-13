// crop/stage.js in the rig document: the fit a viewport with no layout yet gets, and a drag that
// a cancelled pointer ends.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installPopupRig } from '../helpers/popupRig.js';
import { createCropStage } from '../../src/crop/stage.js';

const setup = ({ clientWidth, clientHeight }) => {
  const rig = installPopupRig({ page: 'src/crop/crop.html' });
  Object.assign(rig.byId('viewport'), { clientWidth, clientHeight });
  rig.byId('preview').getContext = () => ({ drawImage() {} });
  const state = { imgW: 400, imgH: 300, zoom: 1, fitScale: 1, crop: { x: 100, y: 100, width: 100, height: 100 } };
  const stage = createCropStage({ state, aspect: () => 1 });
  return { rig, state, stage };
};

test('a viewport that is not laid out yet fits from the window, never at a negative scale', () => {
  for (const clientHeight of [0, 10, 24]) {
    const { rig, state, stage } = setup({ clientWidth: 800, clientHeight });
    try {
      stage.fitToWindow();
      assert.equal(state.fitScale, Math.round(rig.win.innerHeight * 0.72) / 300, `clientHeight ${clientHeight}`);
      assert.equal(rig.byId('image').style.height, `${300 * state.fitScale}px`);
    } finally { rig.restore(); }
  }
  const { rig, state, stage } = setup({ clientWidth: 0, clientHeight: 0 });
  try {
    stage.fitToWindow();
    assert.equal(state.fitScale, 1, 'no width either: the plain scale');
  } finally { rig.restore(); }
});

test('a laid-out viewport fits inside its padding', () => {
  const { rig, state, stage } = setup({ clientWidth: 824, clientHeight: 324 });
  try {
    stage.fitToWindow();
    assert.equal(state.fitScale, 1);
    assert.equal(rig.byId('zoom-label').textContent, '100%');
  } finally { rig.restore(); }
});

test('a drag ends on pointerup and on pointercancel alike', () => {
  for (const end of ['pointerup', 'pointercancel']) {
    const { rig, state } = setup({ clientWidth: 800, clientHeight: 600 });
    try {
      const down = { target: { dataset: {} }, clientX: 150, clientY: 150, pointerId: 1, preventDefault() {} };
      rig.byId('crop-box').fire('pointerdown', down);
      rig.win.fire('pointermove', { clientX: 170, clientY: 160 });
      assert.deepEqual([state.crop.x, state.crop.y], [120, 110], 'the box follows the pointer');
      rig.win.fire(end, {});
      rig.win.fire('pointermove', { clientX: 300, clientY: 300 });
      assert.deepEqual([state.crop.x, state.crop.y], [120, 110], `${end} let go of it`);
    } finally { rig.restore(); }
  }
});
