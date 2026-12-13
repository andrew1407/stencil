// The page every skin's toggle suite wears (tests/ui/<skin>/toggle.test.js, skin/toggleContract.test.js): an
// in-memory localStorage, the notification balloon, the favicon link, the starting face, no reduced motion and
// rAF on a timer. `scene` adds the File and canvas stand-ins a skin's scene picture is encoded through.
import { installDom, createStubElement } from './dom.js';
import { installMemoryStorage } from './memoryStorage.js';
import { publish, EVENTS } from '../../js/eventBus/appBus.js';

// `toast(msg, type, opts)` is what each notification is recorded as. Returns the document (with `link`, the
// favicon), the storage's backing Map (the cases read and seed raw entries) and the recorded toasts.
export const installSkinPage = ({ theme = 'light', toast = (msg) => msg, scene = false } = {}) => {
  globalThis.window ??= new EventTarget();   // the bus the accent change rides
  const store = installMemoryStorage()._map;
  const toasts = [];
  const balloon = createStubElement('stencil-notifications', { notify: (...a) => toasts.push(toast(...a)) });
  const link = createStubElement('link');
  const doc = installDom({
    body: createStubElement('body'),
    getElementById: (id) => (id === 'notify-balloon' ? balloon : null),
    querySelector: (sel) => (sel === 'link[rel="icon"]' ? link : null),
  });
  doc.link = link;
  doc.documentElement.setAttribute('data-theme', theme);
  globalThis.matchMedia = () => ({ matches: false });
  globalThis.requestAnimationFrame = (fn) => setTimeout(fn, 0);
  if (scene) {
    globalThis.File = class { constructor(parts, name, opts) { this.name = name; this.type = opts?.type; } };
    doc.createElement = (tag) => (tag === 'canvas'
      ? createStubElement('canvas', { getContext: () => ({ fillRect() {} }), toBlob: (cb) => cb({}) })
      : createStubElement(tag));
  }
  return { doc, store, toasts };
};

// An app whose accent and face a skin takes over: `calls` records every write in order, a face change stamps
// <html data-theme>, an accent pick announces itself on the bus (a custom one only with `emitCustom`).
export const themedApp = (doc, { accent = 'blue', theme = 'light', emitCustom = false } = {}, over = {}) => {
  const app = {
    image: { width: 1024, height: 768 }, accent, customAccent: null, calls: [],
    get theme() { return doc.documentElement.getAttribute('data-theme'); },
    accents: {
      themeMode: theme,
      setThemeMode(mode) { app.calls.push(['theme', mode]); this.themeMode = mode; doc.documentElement.setAttribute('data-theme', mode); },
      setAccent: (key) => { app.calls.push(['accent', key]); app.accent = key; app.customAccent = null; publish(EVENTS.accentChanged, key); },
      setCustomAccent: (hex) => {
        app.calls.push(['custom', hex]); app.customAccent = hex;
        if (emitCustom) publish(EVENTS.accentChanged, hex);
      },
    },
    ...over,
  };
  return app;
};
