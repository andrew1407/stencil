import { test } from 'node:test';
import assert from 'node:assert';

// fitScale's settled toolbar height (utils/viewportMetrics.js settledContentHeight): a group whose slide has
// started keeps its transitioning max-* untouched while it is measured; one still waiting is read at its natural size.

const group = (style, writes) => {
  const props = new Map(Object.entries(style.vars ?? {}));
  const box = { maxWidth: '', maxHeight: '', minWidth: '', minHeight: '', position: '', display: '', ...style.box,
    getPropertyValue: (k) => props.get(k) ?? '' };
  const watched = new Proxy(box, { set(t, k, v) { writes.push(k); t[k] = v; return true; } });
  return { style: watched, box, classList: { contains: () => true }, get offsetWidth() { writes.push('flush'); return 0; } };
};

const rig = (groups) => {
  const seen = [];
  globalThis.document = {
    querySelectorAll: () => groups,
    getElementById: () => null,
    body: { classList: { contains: () => false } },
  };
  globalThis.window = { get innerHeight() { seen.push(groups.map((g) => ({ ...g.box }))); return 900; } };
  return seen;
};

test('a slide in flight is measured at its end without its max-* ever changing', async () => {
  const { settledContentHeight } = await import('../../js/utils/viewportMetrics.js');
  const writes = [];
  const opening = group({ vars: { '--reveal-ms': '320ms' }, box: { maxWidth: '84px' } }, writes);
  const closing = group({ vars: { '--reveal-ms': '320ms' }, box: { maxWidth: '0px' } }, writes);
  const rising = group({ vars: { '--reveal-ms': '320ms' }, box: { maxHeight: '40px' } }, writes);
  const seen = rig([opening, closing, rising]);
  settledContentHeight();
  assert.ok(!writes.includes('maxWidth') && !writes.includes('maxHeight'), 'no transitioning value is written');
  const [o, c, r] = seen[0];
  assert.equal(o.minWidth, '84px', 'an opening group stands at the width it slides to');
  assert.equal(c.position, 'absolute', 'a closing group is out of the flow, as its display:none will be');
  assert.equal(r.minHeight, '40px', 'a vertical one at its end height');
  for (const g of [opening, closing, rising]) {
    assert.equal(g.box.minWidth, ''); assert.equal(g.box.minHeight, ''); assert.equal(g.box.position, '');
  }
  assert.equal(writes.at(-1), 'flush', 'the put-back values are committed');
});

test('a group still waiting to slide is read at its natural size, then committed back at its start', async () => {
  const { settledContentHeight } = await import('../../js/utils/viewportMetrics.js');
  const writes = [];
  const waiting = group({ box: { maxWidth: '0px' } }, writes);
  const seen = rig([waiting]);
  settledContentHeight();
  assert.equal(seen[0][0].maxWidth, 'none');
  assert.equal(waiting.box.maxWidth, '0px');
  assert.equal(writes.at(-1), 'flush', 'its 0px start is committed again before the slide begins');
});
