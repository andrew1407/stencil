// stencil.fullscreen as three modes over the layer's kinds (js/console/api/fullscreenApi.js): the frozen enum, the
// kind each mode asks the layer for, switching between the two on kinds, isFullscreen, the gate and bad values.
import test from 'node:test';
import assert from 'node:assert/strict';
import { FullscreenMode, createFullscreenApi, fullscreenModeOf, toFullscreenMode } from '../../js/console/api/fullscreenApi.js';

// The layer as ui/fullscreen/layer.js keeps it: no kind leaves, the live kind leaves, another kind switches or enters.
const rig = (start = null) => {
  let kind = start;
  const calls = [], gated = [];
  const app = {
    fullscreenKind: () => kind,
    toggleFullscreen: (k) => { calls.push(k); kind = k == null || k === kind ? null : k; },
  };
  const { api } = createFullscreenApi({ app, gate: (what) => gated.push(what) });
  return { api, calls, gated };
};

test('the enum is frozen and names the three modes', () => {
  assert.deepEqual({ ...FullscreenMode }, { NONE: 'none', WINDOWED: 'windowed', FULLSCREEN: 'fullscreen' });
  assert.ok(Object.isFrozen(FullscreenMode));
  assert.throws(() => { 'use strict'; FullscreenMode.NONE = 'x'; }, TypeError);
});

test('each mode reads from the layer kind it stands for', () => {
  assert.equal(fullscreenModeOf(null), 'none');
  assert.equal(fullscreenModeOf('window'), 'windowed');
  assert.equal(fullscreenModeOf('screen'), 'fullscreen');
  assert.equal(fullscreenModeOf(undefined, true), 'windowed', 'a layer with no kind to tell, on, is the in-window one');
});

test('setting a mode asks the layer for its kind, switches between the two, and leaves with none', () => {
  const { api, calls } = rig();
  api.fullscreen = FullscreenMode.WINDOWED;
  api.fullscreen = FullscreenMode.FULLSCREEN;
  assert.deepEqual(calls, ['window', 'screen'], 'windowed into the window, then switched to the screen');
  assert.equal(api.fullscreen, 'fullscreen');
  assert.equal(api.isFullscreen, true);
  api.fullscreen = FullscreenMode.FULLSCREEN;
  assert.equal(calls.length, 2, 'the live mode asks nothing');
  api.fullscreen = FullscreenMode.NONE;
  assert.deepEqual(calls, ['window', 'screen', undefined]);
  assert.equal(api.fullscreen, 'none');
  assert.equal(api.isFullscreen, false);
});

test('only the three words are taken, a flag included among what throws, and only an on mode is gated', () => {
  for (const mode of Object.values(FullscreenMode)) assert.equal(toFullscreenMode(mode), mode);
  for (const bad of [true, false, 'screen', 'window', 1, 0, null, undefined, 'FULLSCREEN']) assert.throws(() => toFullscreenMode(bad), TypeError);
  const { api, gated, calls } = rig('window');
  api.fullscreen = 'none';
  assert.deepEqual(gated, [], 'leaving is never refused');
  api.fullscreen = 'windowed';
  assert.deepEqual(gated, ['fullscreen']);
  assert.throws(() => { api.fullscreen = 'big'; }, /'none', 'windowed', 'fullscreen'/);
  assert.throws(() => { api.fullscreen = true; }, TypeError);
  assert.throws(() => { api.fullscreen = false; }, TypeError);
  assert.equal(calls.length, 2, 'a bad value asks the layer nothing');
});
