// The toolbar's style and page controls (js/ui/bindings/controls/styleControls.js, pageAndDisplay.js): each control
// hands its value to the one setter it names. A slider's drag previews without persisting and its release commits;
// the tint's drag repaints at most once per pause and its release commits once, the pending preview dropped; a page
// size typed in the active unit is stored in cm, and one that is no number falls back to A4.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../../helpers/dom.js';

const doc = installDom({ autoCreateById: true }, { window: { addEventListener() {}, removeEventListener() {} } });
// The native <select>s stand in for themselves: the app's dropdown face is customSelect's own suite.
for (const id of ['page-size', 'unit-select', 'page-fit', 'page-anchor']) doc.getElementById(id).dataset.csEnhanced = '1';
const byId = doc.getElementById;
doc.getElementById = (id) => (id === 'copy-image' ? null : byId(id));   // the copy menu is tests/ui/export/'s

const { wireStyleControls } = await import('../../../../js/ui/bindings/controls/styleControls.js');
const { wirePageAndDisplayControls } = await import('../../../../js/ui/bindings/controls/pageAndDisplay.js');

const calls = [];
const recorder = (prefix) => new Proxy({}, { get: (_, name) => (...args) => { calls.push([`${prefix}${String(name)}`, ...args]); } });
const app = { unit: 'in', pageFit: 'fit', pageAnchor: 'center', settings: recorder(''), imageModel: recorder('image.'), export: recorder('export.') };
wireStyleControls(app);
wirePageAndDisplayControls(app);

const fire = (id, type, target) => { calls.length = 0; doc.getElementById(id).dispatch(type, { target: Object.assign(createStubElement('input'), target) }); return calls; };

test('each style control reaches its own setter', () => {
  const rows = [
    ['flip-horizontal', 'click', {}, [['image.flipImage']]],
    ['rotate-left', 'click', {}, [['image.rotateImage', -1]]],
    ['rotate-right', 'click', {}, [['image.rotateImage', 1]]],
    ['line-color', 'change', { value: '#112233' }, [['setColor', '#112233']]],
    ['point-color', 'change', { value: '#445566' }, [['setPointColor', '#445566']]],
    ['line-thickness', 'input', { value: '7' }, [['setThickness', '7', { persist: false }]]],
    ['line-thickness', 'change', { value: '7' }, [['setThickness', '7']]],
    ['point-size', 'input', { value: '9' }, [['setPointSize', '9', { persist: false }]]],
    ['point-size', 'change', { value: '9' }, [['setPointSize', '9']]],
    ['line-style', 'change', { value: 'dashed' }, [['setLineStyle', 'dashed']]],
    ['image-filter', 'change', { value: 'bw' }, [['setImageFilter', 'bw']]],
  ];
  for (const [id, type, target, want] of rows) assert.deepEqual(fire(id, type, target), want, `${id} ${type}`);
});

test('each page and display control reaches its own setter; a typed size is stored in cm', () => {
  const rows = [
    ['page-size', 'change', { value: 'Letter' }, [['setPageSize', 'Letter']]],
    ['custom-page-width', 'change', { value: '10' }, [['setCustomPageWidth', 25.4]]],
    ['custom-page-height', 'change', { value: '2' }, [['setCustomPageHeight', 5.08]]],
    ['custom-page-width', 'change', { value: 'wide' }, [['setCustomPageWidth', 21]]],
    ['custom-page-height', 'change', { value: '' }, [['setCustomPageHeight', 29.7]]],
    ['unit-select', 'change', { value: 'mm' }, [['setUnit', 'mm']]],
    ['page-fit', 'change', { value: 'fill' }, [['set', 'pageFit', 'fill']]],
    ['page-anchor', 'change', { value: 'top' }, [['set', 'pageAnchor', 'top']]],
    ['show-points', 'change', { checked: false }, [['setShowPoints', false]]],
    ['show-lines', 'change', { checked: true }, [['setShowLines', true]]],
    ['compare-mode', 'change', { value: 'split' }, [['setCompareMode', 'split']]],
  ];
  for (const [id, type, target, want] of rows) {
    const got = fire(id, type, target).map((c) => c.map((v) => (typeof v === 'number' ? Math.round(v * 1000) / 1000 : v)));
    assert.deepEqual(got, want, `${id} ${JSON.stringify(target)}`);
  }
});

test('a tint drag shows at once, repaints once per pause, and its release commits once with nothing left pending', (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const ctxTint = doc.getElementById('ctx-tint-color');
  fire('filter-color', 'input', { value: '#100000' });
  doc.getElementById('filter-color').dispatch('input', { target: { value: '#200000' } });
  assert.deepEqual([app.filterColor, ctxTint.value, calls], ['#200000', '#200000', []], 'shown and mirrored, nothing repainted yet');
  t.mock.timers.tick(80);
  assert.deepEqual(calls, [['setFilterColor', '#200000', { persist: false }]], 'one preview, of the last value');
  calls.length = 0;
  doc.getElementById('filter-color').dispatch('input', { target: { value: '#300000' } });
  doc.getElementById('filter-color').dispatch('change', { target: { value: '#300000' } });
  t.mock.timers.tick(1000);
  assert.deepEqual(calls, [['setFilterColor', '#300000']], 'the release commits, and the preview it overtook never runs');
});
