// Names across a pairing (contracts/pair §4–§5): what a browser calls itself to a peer — the browser and
// the system, as in "Chrome on macOS", never a project's or a file's name — and a peer's name as shown.
// Desktop twin: the machine's name, without its .local, in desktop/src/app/pair/window/PairWindow.cpp.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };

// §4: a cap in characters counts code points, so every surface cuts at the same place.
export const charCount = (s) => { let n = 0; for (const _ of s) n += 1; return n; };
export const cutChars = (s, max) => (s.length <= max ? s : [...s].slice(0, max).join(''));
// §4's control characters: C0, DEL, C1 and the bidi and format controls a peer's name may not carry.
const CONTROLS = /[\u0000-\u001f\u007f-\u009f\u061c\u200e\u200f\u202a-\u202e\u2066-\u2069]/g;
// A peer's string as shown: well-formed, control characters removed, cut to `max`.
export const cleanName = (s, max = PAIR.caps.maxNameChars) => cutChars(String(s ?? '').toWellFormed().replace(CONTROLS, ''), max);

const BROWSERS = [
  ['Microsoft Edge', /Edg\//, 'Edge'], ['Opera', /OPR\//, 'Opera'], ['Brave', null, 'Brave'],
  ['Firefox', /Firefox\//, 'Firefox'], ['Google Chrome', /Chrome\//, 'Chrome'], ['Chromium', /Chromium\//, 'Chromium'],
  ['Safari', /Version\/[\d.]+ (?:Mobile\/\S+ )?Safari\//, 'Safari'],
];
// iOS first: an iPhone's agent also says "Mac OS X".
const SYSTEMS = [
  [/iPhone|iPad|^iOS$/, 'iOS'], [/^macOS$|Mac OS X|Macintosh/, 'macOS'], [/^Windows$|Windows NT/, 'Windows'],
  [/^Android$|Android/, 'Android'], [/^Chrome OS$|CrOS/, 'ChromeOS'], [/^Linux$|Linux/, 'Linux'],
];

export const deviceName = (nav = globalThis.navigator) => {
  const brands = (nav?.userAgentData?.brands ?? []).map((b) => b.brand);
  const ua = String(nav?.userAgent ?? '');
  const browser = BROWSERS.find(([brand, re]) => brands.includes(brand) || (re && re.test(ua)))?.[2] ?? '';
  const where = String(nav?.userAgentData?.platform || ua);
  const system = SYSTEMS.find(([re]) => re.test(where))?.[1] ?? '';
  if (browser && system) return `${browser} on ${system}`;
  return browser || system || 'Stencil';
};
