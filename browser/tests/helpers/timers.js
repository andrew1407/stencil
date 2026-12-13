// Timers that fire only when a case advances them, for the gesture machines that take an injected
// setTimer / clearTimer. Unlike speech.js stubClock there is no running clock: advance(ms) fires
// every job whose own delay is <= ms, whatever was advanced before.

export const stubTimers = () => {
  const jobs = new Map();
  let seq = 0;
  return {
    setTimer: (fn, ms) => { jobs.set(++seq, { fn, ms }); return seq; },
    clearTimer: (id) => jobs.delete(id),
    get pending() { return jobs.size; },
    advance(ms) {
      for (const [id, job] of [...jobs]) {
        if (job.ms <= ms) { jobs.delete(id); job.fn(); }
      }
    },
  };
};

// Waits for `ok()` to hold, a turn of the event loop (and its due timers) at a time, in place of a fixed sleep:
// it returns as soon as the condition does, and fails naming `what` when it never comes within `ms`. Its own
// timer and clock are the real ones, so under a test's mocked clock it still waits, and still gives up.
const realSetTimeout = setTimeout;
const realNow = Date.now.bind(Date);
export const until = async (ok, what = 'the condition', ms = 4000) => {
  const deadline = realNow() + ms;
  for (;;) {
    if (ok()) return;
    if (realNow() > deadline) throw new Error(`never happened: ${what}`);
    await new Promise((r) => realSetTimeout(r, 1));
  }
};

// Every setTimeout / setInterval started while it is installed, until cleared or (a timeout) fired: what a
// teardown left running, with no count of the process's other timers. `settled()` waits for the short ones
// to fire and fails naming the delays still held.
export const timerLedger = (t) => {
  const real = { setTimeout, clearTimeout, setInterval, clearInterval };
  const held = new Map();
  let started = 0;
  const clear = (fn) => (h) => { held.delete(h); return fn(h); };
  globalThis.setTimeout = (fn, ms, ...args) => {
    const h = real.setTimeout(() => { held.delete(h); fn(...args); }, ms);
    held.set(h, ms); started += 1;
    return h;
  };
  globalThis.setInterval = (fn, ms, ...args) => {
    const h = real.setInterval(fn, ms, ...args);
    held.set(h, ms); started += 1;
    return h;
  };
  globalThis.clearTimeout = clear(real.clearTimeout);
  globalThis.clearInterval = clear(real.clearInterval);
  t.after(() => { for (const h of held.keys()) real.clearTimeout(h); Object.assign(globalThis, real); });
  return {
    get started() { return started; },
    get held() { return [...held.values()]; },
    async settled(what = 'every timer given back', ms = 2000) {
      const deadline = Date.now() + ms;
      while (held.size) {
        if (Date.now() > deadline) throw new Error(`never happened: ${what} (still held, ms: ${[...held.values()].join(', ')})`);
        await new Promise((r) => real.setTimeout(r, 1));
      }
    },
  };
};

// Everything the code under test could still do later, done now: the test's mocked clock (t.mock.timers, enabled
// before the code ran) is put an hour on and the promise jobs that follow are drained, a few rounds over. A negative
// asserted after it holds for any delay, where a real sleep only covers work quicker than the sleep.
export const runOut = async (t, { ms = 3_600_000, rounds = 5 } = {}) => {
  for (let i = 0; i < rounds; i++) {
    t.mock.timers.tick(ms);
    await new Promise((r) => setImmediate(r));
  }
};
export const mockClock = (t) => { t.mock.timers.enable({ apis: ['setTimeout', 'setInterval'] }); };

// The event loop turned `turns` times: every promise job queued by then has run. For a negative over code that
// waits on promises alone (a loopback link delivers in microtasks); a timer is not waited out — mock the clock for one.
export const flush = async (turns = 30) => { for (let i = 0; i < turns; i++) await new Promise((r) => setImmediate(r)); };
