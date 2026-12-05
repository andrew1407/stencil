// How a page script is injected: the kit and its entry go in as files (content/pageKit/), then
// the call runs beside them in the same frames and world, its arguments structured-cloned.
// The kit lives on the ISOLATED world's globalThis, where the page cannot reach it.

export const PAGE_KIT_FILE = 'src/content/pageKit/kit.js';

// The files one page script needs, kit first.
export const kitFiles = (...entries) => [PAGE_KIT_FILE, ...entries.map((e) => `src/content/pageKit/${e}.js`)];

// chrome.scripting.executeScript(call) after `files` loaded into the call's target and world.
export const executeWithKit = async ({ files = [PAGE_KIT_FILE], ...call }) => {
  await chrome.scripting.executeScript({ target: call.target, ...(call.world ? { world: call.world } : {}), files });
  return chrome.scripting.executeScript(call);
};
