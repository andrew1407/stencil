// A panel document the popup's modules can load in: every module of popup/ looks its nodes up at
// import time, so getElementById answers a stub per id (the same one each time), the chrome stub
// answers storage and messaging, and the window carries the timers and media queries they read.
import { installChromeStub } from './chromeStub.js';
import { installDom, stubDoc, stubEl, stubWin } from './domStub.js';

// A stub that answers any selector with a remembered child, so a chained lookup never throws.
const lenientEl = (tag = 'div', opts = {}) => {
  const found = new Map();
  let el = null;
  el = stubEl(tag, {
    querySelector: (sel) => { if (!found.has(sel)) found.set(sel, lenientEl()); return found.get(sel); },
    querySelectorAll: () => [],
    closest: () => null,
    focus() {}, blur() {}, select() {}, scrollIntoView() {}, replaceChildren() {}, insertBefore() {},
    insertAdjacentHTML(_where, html) { el.innerHTML += html; },
    checked: false, disabled: false, options: [], selectedIndex: -1,
    clientWidth: 0, clientHeight: 0, scrollTop: 0, scrollHeight: 0,
    ...opts,
  });
  return el;
};

// `page` picks the surface: popup.html, or the side panel / DevTools documents that also take drops.
export const installPopupRig = ({ local = {}, sync = {}, session = {}, respond, page = 'src/popup/popup.html' } = {}) => {
  const byId = new Map();
  const getElementById = (id) => { if (!byId.has(id)) byId.set(id, lenientEl('div', { id })); return byId.get(id); };
  const doc = stubDoc({
    createElement: (t) => lenientEl(t),
    getElementById,
    querySelector: (sel) => getElementById(`@${sel}`),
    body: lenientEl('body'), documentElement: lenientEl('html'), head: lenientEl('head'),
    visibilityState: 'visible', hidden: false,
  });
  const store = new Map();
  const win = stubWin({ location: new URL(`chrome-extension://stencil-ext/${page}`) });
  const restoreDom = installDom({
    document: doc, window: win, location: win.location,
    localStorage: { getItem: (k) => (store.has(k) ? store.get(k) : null), setItem: (k, v) => store.set(k, String(v)), removeItem: (k) => store.delete(k) },
    matchMedia: win.matchMedia,
    requestAnimationFrame: (fn) => setTimeout(fn, 0), cancelAnimationFrame: (id) => clearTimeout(id),
    ResizeObserver: class { observe() {} unobserve() {} disconnect() {} },
    IntersectionObserver: class { observe() {} unobserve() {} disconnect() {} },
    MutationObserver: class { observe() {} disconnect() {} },
    getComputedStyle: () => ({ getPropertyValue: () => '', backgroundColor: 'rgb(1, 2, 3)', borderTopColor: 'rgb(4, 5, 6)' }),
    HTMLSelectElement: class { get value() { return this._value; } set value(v) { this._value = v; } },
    Option: function Option(text = '', value = text) { return lenientEl('option', { textContent: text, value }); },
  });
  const chrome = installChromeStub({ local, sync, session, respond });
  globalThis.chrome.tabs = { query: async () => [], get: async () => null, onActivated: { addListener() {} }, onUpdated: { addListener() {} }, onRemoved: { addListener() {} } };
  globalThis.chrome.scripting = { executeScript: async () => [] };
  globalThis.chrome.runtime.getURL = (p) => `chrome-extension://stencil-ext/${p}`;
  // Hands every storage.onChanged listener one change, as Chrome would after a write elsewhere.
  const change = (area, changes) => { for (const fn of [...chrome.changedListeners]) fn(changes, area); };
  return {
    doc, win, chrome, byId: getElementById, change,
    restore: () => { chrome.restore(); restoreDom(); },
  };
};
