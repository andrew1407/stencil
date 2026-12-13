// The two-layer stage the draw tests drive (js/core/draw/renderer.js): the app's base ctx and an
// overlay canvas, each recording into its own list, a Renderer over them, and take() to empty both.
// The overlay attaches with no picture, as the view does at boot, so useOverlay asks for no frame
// before the test's own; `imageAtAttach: true` attaches with the picture set (useOverlay then asks
// for one). The caller passes Renderer so it imports it after installing its OffscreenCanvas.
import { recordingCtx } from './recordingCtx.js';

export const layeredStage = (Renderer, app, { imageAtAttach = false } = {}) => {
  const base = recordingCtx(app.canvas);
  app.ctx = base.ctx;
  const overlay = { width: 0, height: 0 };
  const top = recordingCtx(overlay);
  overlay.getContext = () => top.ctx;
  const r = new Renderer(app);
  const image = app.image;
  if (!imageAtAttach) app.image = null;
  r.useOverlay(overlay);
  app.image = image;
  const take = () => {
    const out = { base: [...base.calls], top: [...top.calls] };
    base.calls.length = 0;
    top.calls.length = 0;
    return out;
  };
  return { r, overlay, base, top, take };
};
