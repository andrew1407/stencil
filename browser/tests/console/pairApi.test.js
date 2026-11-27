// stencil.pair's invite and accept (js/console/api/pairApi.js): an answer that does not decode leaves the
// invite open for a corrected paste, an invite is forgotten only once spent or expired, and a second
// invite() gives the first one's place back.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createPairApi } from '../../js/console/api/pairApi.js';

// An invite as the controller mints one: `accept` judged by `answers`, a map of answer code → outcome.
const rig = (answers = {}) => {
  const made = [];
  const app = { pairing: {
    state: { status: 'hosting', role: 'host', peers: [], shared: [] },
    invite: async () => {
      const inv = { code: `STENCIL-INVITE-${made.length + 1}`, spent: false, expired: false, cancelled: 0, tried: [],
        cancel: () => { inv.cancelled += 1; },
        accept: async (answer) => {
          inv.tried.push(answer);
          const out = answers[answer] ?? 'bad';
          if (out === 'bad') throw new Error('that is not an answer code');
          if (out === 'expired') { inv.expired = true; throw new Error('the invite expired'); }
          inv.spent = true;
          if (out === 'refused') throw new Error('the guest could not be reached');
          return 'joined';
        } };
      made.push(inv);
      return inv;
    },
    leave() {},
  } };
  const { api, setFacade } = createPairApi({ app, guard: (x) => x });
  setFacade({});
  return { pair: api.pair, made };
};

test('accept with no invite waiting says to make one', async () => {
  const { pair } = rig();
  await assert.rejects(pair.accept('STENCIL-ANSWER-1'), /no invite is waiting/);
});

test('an answer that does not decode leaves the invite open for a corrected paste', async () => {
  const { pair, made } = rig({ good: 'ok' });
  assert.equal(await pair.invite(), 'STENCIL-INVITE-1');
  await assert.rejects(pair.accept('garbled'), /not an answer code/);
  await assert.rejects(pair.accept('garbled again'), /not an answer code/, 'still the same invite, not "no invite is waiting"');
  assert.equal(await pair.accept('good'), 'joined');
  assert.deepEqual(made[0].tried, ['garbled', 'garbled again', 'good']);
  assert.equal(made.length, 1, 'no second invite was needed');
});

test('a spent invite is forgotten, whether its guest got in or not; so is an expired one', async () => {
  for (const [answer, outcome] of [['good', 'ok'], ['unreachable', 'refused'], ['late', 'expired']]) {
    const { pair } = rig({ [answer]: outcome });
    await pair.invite();
    await pair.accept(answer).catch(() => {});
    await assert.rejects(pair.accept(answer), /no invite is waiting/, outcome);
  }
});

test('an invite takes the access it was made with, the default a viewer', async () => {
  const { pair, made } = rig();
  await pair.invite();
  await pair.invite('edit');
  assert.deepEqual(made.map((i) => i.access), ['view', 'edit']);
  await assert.rejects(pair.invite('admin'), /access must be 'edit' or 'view'/);
});

test('a second invite() cancels the first, and accept then answers the newest', async () => {
  const { pair, made } = rig({ good: 'ok' });
  await pair.invite();
  assert.equal(made[0].cancelled, 0);
  assert.equal(await pair.invite(), 'STENCIL-INVITE-2');
  assert.equal(made[0].cancelled, 1, 'the first gives its place back');
  assert.equal(made[1].cancelled, 0);
  await pair.accept('good');
  assert.deepEqual([made[0].tried, made[1].tried], [[], ['good']]);
});

test('a spent invite is not cancelled again by the next one; leave cancels the one waiting', async () => {
  const { pair, made } = rig({ good: 'ok' });
  await pair.invite();
  await pair.accept('good');
  await pair.invite();
  assert.equal(made[0].cancelled, 0);
  pair.leave();
  assert.equal(made[1].cancelled, 1);
  await assert.rejects(pair.accept('good'), /no invite is waiting/);
});
