// Tests that drive a debounce on the mocked clock: what the timer starts settles over real
// event-loop turns, so wait for `done`, or for the turns to run out when nothing should happen.
import { setImmediate as turn } from 'node:timers/promises';

export const settled = async (done = () => false) => { for (let i = 0; i < 50 && !done(); i += 1) await turn(); };
