import { StencilElement, hostTag, define, wireModalShell } from '../base.js';
import { notify } from '../../utils.js';
import { pageNaturalSize } from '../../core/settings/units.js';
import { cropAspect, centeredCrop, scaleCropCentered, cropChange, isLandscapeOrientation } from '../../core/parse/cropGeometry.js';
import { icon, spinIconOnce } from '../icons.js';
import { pinWidestFace } from '../motion/control/fx.js';
import { createCropOverlay, cropOrientFaces, freshCropState } from '../openImage/crop.js';
import { wireCropFit } from './cropFit.js';
import { wireCropSizeFields } from '../cropSize/fields.js';

// A rect over the original image, locked to the page aspect; confirm stores it without
// replacing the original. Geometry runs in the shared core (cropGeometry.js → wasm).
export class StencilCropModal extends StencilElement {
  static inner() {
    return `
        <div class="app-modal" style="max-width:calc(100vw - 32px);">
            <div class="settings-header">
                <h2>${icon('crop', { size: 18 })} Crop Image</h2>
                <button class="app-modal-close btn-icon-text" id="crop-close">${icon('x', { size: 14 })}<span>Close</span></button>
            </div>
            <div class="settings-body" style="display:flex;flex-direction:column;align-items:center;gap:12px;min-height:0;overflow:hidden;scrollbar-gutter:auto;">
                <!-- The window's free room; the stage inside is exactly the picture, fitted to it (cropFit.js). -->
                <div class="crop-fit" style="flex:1 1 auto;min-height:0;align-self:stretch;display:flex;align-items:center;justify-content:center;">
                    <div id="crop-stage" style="position:relative;flex:none;line-height:0;background:#222;">
                        <img id="crop-image-el" alt="Crop preview" style="display:block;width:100%;height:100%;user-select:none;-webkit-user-drag:none;">
                        <!-- Dimming backdrop lives in its own clip layer so the huge box-shadow is
                             clipped to the image, while the crop box + corner handles below sit in
                             the UNclipped stage (else handles at the image edge get sliced in half). -->
                        <div id="crop-shade-clip" style="position:absolute;inset:0;overflow:hidden;pointer-events:none;">
                            <div id="crop-shade" style="position:absolute;box-shadow:0 0 0 9999px rgba(0,0,0,0.45);display:none;"></div>
                        </div>
                        <div id="crop-box" style="position:absolute;box-sizing:border-box;border:2px solid var(--accent-2);cursor:move;display:none;">
                            <span class="crop-handle" data-corner="0" style="position:absolute;width:14px;height:14px;background:var(--accent-2);border:2px solid #fff;border-radius:50%;left:-8px;top:-8px;cursor:nwse-resize;"></span>
                            <span class="crop-handle" data-corner="1" style="position:absolute;width:14px;height:14px;background:var(--accent-2);border:2px solid #fff;border-radius:50%;right:-8px;top:-8px;cursor:nesw-resize;"></span>
                            <span class="crop-handle" data-corner="2" style="position:absolute;width:14px;height:14px;background:var(--accent-2);border:2px solid #fff;border-radius:50%;right:-8px;bottom:-8px;cursor:nwse-resize;"></span>
                            <span class="crop-handle" data-corner="3" style="position:absolute;width:14px;height:14px;background:var(--accent-2);border:2px solid #fff;border-radius:50%;left:-8px;bottom:-8px;cursor:nesw-resize;"></span>
                        </div>
                    </div>
                </div>
                <div id="crop-dims" style="display:flex;align-items:center;gap:6px;font-size:13px;color:var(--text-muted);">
                    <input type="number" id="crop-size-w" min="1" step="1" aria-label="Crop width (px)" data-title="Crop width in pixels — the height follows the page aspect" style="width:72px;padding:4px 8px;text-align:center;font-size:13px;">
                    <span>×</span>
                    <input type="number" id="crop-size-h" min="1" step="1" aria-label="Crop height (px)" data-title="Crop height in pixels — the width follows the page aspect" style="width:72px;padding:4px 8px;text-align:center;font-size:13px;">
                    <span>px · <span id="crop-dims-orient">Portrait</span></span>
                </div>
            </div>
            <div class="settings-footer">
                <!-- Hint first, every button after it: text left, buttons right — and when the
                     footer wraps, the hint takes the top line and ALL the buttons the row below
                     (the same rule the projects footer and the desktop FooterWrap follow). -->
                <span class="footer-hint">Drag to move · drag a corner to resize (aspect locked to the page).</span>
                <button id="crop-orientation" class="btn-icon-text" data-title="Swap landscape / portrait — flips the crop orientation">${icon('swap', { size: 14 })}<span>Landscape</span></button>
                <button id="crop-cancel" class="btn-icon-text">${icon('x', { size: 14 })}<span>Cancel</span></button>
                <button id="crop-apply" class="btn-icon-text">${icon('check', { size: 14 })}<span>Apply Crop</span></button>
            </div>
        </div>
    `;
  }
  static template() { return hostTag('stencil-crop-modal', 'id="crop-modal-overlay" class="app-modal-overlay"', StencilCropModal.inner()); }

  wire(app) {
    const overlay = document.getElementById('crop-modal-overlay');
    const stage = document.getElementById('crop-stage');
    const img = document.getElementById('crop-image-el');
    const box = document.getElementById('crop-box');
    const shade = document.getElementById('crop-shade');
    const dimsOrient = this.$('crop-dims-orient');
    const orientBtn = document.getElementById('crop-orientation');

    const state = freshCropState();

    // Page natural dimensions (cm), not orientation-swapped.
    const pageDims = () => pageNaturalSize(app);

    const sizeFields = wireCropSizeFields({ width: this.$('crop-size-w'), height: this.$('crop-size-h'),
      read: () => ({ rect: state.rect, aspect: state.aspect, iw: state.iw, ih: state.ih }),
      apply: (r) => { state.rect = r; crop.render(); } });
    const renderDims = () => { sizeFields.render(); dimsOrient.textContent = state.landscape ? 'Landscape' : 'Portrait'; };
    const crop = createCropOverlay({ state, els: { box, shade, orient: orientBtn }, pageDims, media: () => img,
                                     renderDims, pinFaces: false });

    // The picture fills the window's free room, re-fitted on every resize; the box follows its scale.
    const fit = wireCropFit({ overlay, box: overlay.querySelector('.app-modal'), frame: stage.parentElement,
                              stage, footer: overlay.querySelector('.settings-footer') },
                            () => ({ iw: state.iw, ih: state.ih }), (sc) => { state.scale = sc; crop.render(); });

    // Seeding hangs off the shell, not the click: the window is also opened without one
    // (stencil.openCropWindow). The size is the model's, so the window fits before the src decodes.
    const seedPreview = () => {
      if (!app.originalImage || !app.imageDataUrl) return;
      // The rotated original, so the crop rect (in rotated pixel space) lines up.
      const orig = app.imageModel.effectiveOriginalDims();
      const iw = state.iw = orig.width;
      const ih = state.ih = orig.height;
      state.rect = app.cropRect ? { ...app.cropRect } : centeredCrop(iw, ih, cropAspect(pageDims().width, pageDims().height, isLandscapeOrientation(iw, ih)));
      state.landscape = isLandscapeOrientation(state.rect.width, state.rect.height);
      state.aspect = cropAspect(pageDims().width, pageDims().height, state.landscape);
      img.src = app.imageModel.effectiveOriginalDataUrl();
      // The chrome the window is measured with: the size line, and the toggle at its widest face, so
      // a flip never re-wraps the footer (desktop twin: the button fixed to its longer face).
      fit.fitWindow(() => { renderDims(); crop.renderFace(); pinWidestFace(orientBtn, cropOrientFaces()); });
    };

    const { open, close } = wireModalShell(overlay, null, document.getElementById('crop-close'), {
      originEl: () => document.getElementById('crop-image'), onOpen: seedPreview,   // from its own button, and back
      onClose: () => { crop.settle(); box.style.display = 'none'; }
    });

    const openCrop = () => {
      if (!app.originalImage || !app.imageDataUrl) {
        notify('Open an image first', 'fail');
        return;
      }
      open();
    };
    document.getElementById('crop-image').addEventListener('click', openCrop);

    // Wheel / trackpad pinch (a ctrl+wheel event in Chromium) over the crop rect scales it
    // from its centre; passive:false to preventDefault.
    stage.addEventListener('wheel', e => {
      if (box.style.display === 'none' || state.iw <= 0) return;
      const b = box.getBoundingClientRect();
      if (e.clientX < b.left || e.clientX > b.right || e.clientY < b.top || e.clientY > b.bottom) return;
      e.preventDefault();
      const factor = Math.pow(1.0015, -e.deltaY);
      state.rect = scaleCropCentered(state.rect, factor, state.aspect, state.iw, state.ih);
      crop.reanchor(e.clientX, e.clientY);
      crop.render();
    }, { passive: false });

    // spun AFTER recenter(): that repaints the glyph, which would drop a running turn.
    orientBtn.addEventListener('click', () => { state.landscape = !state.landscape; crop.recenter(true); spinIconOnce(orientBtn); });
    document.getElementById('crop-cancel').addEventListener('click', close);

    document.getElementById('crop-apply').addEventListener('click', async () => {
      const change = app.cropRect ? cropChange(app.cropRect, state.rect) : { orientationChanged: false };
      if (change.orientationChanged && app.lines.length > 0 &&
          !(await app.confirm('Changing the crop orientation will remove all placed lines and points. Continue?', { title: 'Change orientation', danger: true, confirmIcon: 'crop' }))) {
        return;
      }
      const hadLines = app.lines.length;
      app.imageModel.applyCrop(state.rect, { recalc: true });
      close();
      if (change.orientationChanged && hadLines) notify('Cropped — lines removed (orientation changed)', 'ok');
      else notify('Image cropped', 'ok');
    });
  }
}
define('stencil-crop-modal', StencilCropModal);
