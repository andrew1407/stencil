// stencil.fullscreen as one of three modes rather than a flag: off, fullscreen inside the window, or the whole
// screen. The facade's words over the layer's own kinds (ui/fullscreen/layer.js: null | 'window' | 'screen').
// Desktop twin: FullscreenController's active/inWindow pair.

export const FullscreenMode = Object.freeze({ NONE: 'none', WINDOWED: 'windowed', FULLSCREEN: 'fullscreen' });
const KIND_OF = Object.freeze({ none: null, windowed: 'window', fullscreen: 'screen' });
const MODES = Object.freeze(Object.values(FullscreenMode));

// The mode a layer kind stands for; a layer with no kind to report is the in-window one while its class is on.
export const fullscreenModeOf = (kind, on = false) =>
  kind === 'screen' ? FullscreenMode.FULLSCREEN : kind === 'window' || (kind == null && on) ? FullscreenMode.WINDOWED : FullscreenMode.NONE;

// A mode as set: one of the three words only; a flag or any other value throws.
export const toFullscreenMode = (v) => {
  if (MODES.includes(v)) return v;
  throw new TypeError(`stencil.fullscreen takes ${MODES.map((m) => `'${m}'`).join(', ')} (stencil.FullscreenMode), not ${JSON.stringify(v)}`);
};

// The members over `app`: the mode, its setter (through `gate` for anything but off), and whether any is on.
export const createFullscreenApi = ({ app, gate }) => {
  const mode = () => fullscreenModeOf(typeof app.fullscreenKind === 'function' ? app.fullscreenKind() : null,
    typeof document !== 'undefined' && !!document.body?.classList.contains('fullscreen-mode'));
  const api = {
    FullscreenMode,
    get fullscreen() { return mode(); },
    set fullscreen(v) {
      const want = toFullscreenMode(v);
      if (want !== FullscreenMode.NONE) gate('fullscreen');
      const now = mode();
      if (want === now || typeof app.toggleFullscreen !== 'function') return;
      // The layer's toggle: no kind leaves whichever is on; a kind switches to it, or enters it.
      app.toggleFullscreen(want === FullscreenMode.NONE ? undefined : KIND_OF[want]);
    },
    get isFullscreen() { return mode() !== FullscreenMode.NONE; },
  };
  return { api, setFacade: () => {} };
};
