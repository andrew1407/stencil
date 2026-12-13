// The suites' wait-for-a-condition helper (tests/helpers/timers.js until): it returns as soon as the condition
// holds and gives up naming what never came, under a test's mocked setTimeout and Date as under the real ones —
// a wait that could not give up would hold the whole run.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { until } from '../../helpers/timers.js';

const [realSetTimeout, realClearTimeout] = [setTimeout, clearTimeout];
// What `until` did within a real second: 'held', its error's message, or 'still waiting'. The wait is let go
// afterwards either way, so a helper that cannot give up fails here and does not hang the file.
const outcome = async (ok, ms) => {
  let released = false;
  const waited = until(() => released || ok(), 'the thing', ms).then(() => 'held', (e) => e.message);
  let cap = null;
  const capped = new Promise((r) => { cap = realSetTimeout(() => r('still waiting'), 1000); });
  const result = await Promise.race([waited, capped]);
  realClearTimeout(cap);
  released = true;
  await waited;
  return result;
};

// [the clock the test mocked]
for (const apis of [[], ['setTimeout'], ['Date'], ['setTimeout', 'Date']]) {
  const name = apis.length ? `with ${apis.join(' and ')} mocked` : 'on the real clock';
  test(`${name}: a condition that comes is waited for, one that never comes is given up on by name`, async (t) => {
    if (apis.length) t.mock.timers.enable({ apis });
    let turns = 0;
    assert.equal(await outcome(() => ++turns > 3, 500), 'held');
    assert.equal(await outcome(() => false, 30), 'never happened: the thing');
  });
}
