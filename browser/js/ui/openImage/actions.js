// What the Open-Image dialog's three buttons do: resolve the chosen source to a still-image
// File, then open it here, in a new tab, or over the current project. Split out of openImageModal.
import { notify } from '../../utils.js';
import { toFrameIfVideo } from '../../core/image/sourceLoader.js';
import { gifFrameFile, isGifFile } from '../../core/export/gifFrames.js';
import { fetchUrlToFile } from '../../net/mediaFetch.js';
import { openImageHere, replaceProjectImage } from '../../core/launch/openFlow.js';
import { placeNewImage } from '../pair/guest/target.js';

export function wireOpenActions({ app, els, preview, src, frameSeconds, openOpts, target, canReplace, close }) {
  const { hereBtn, newTabBtn, replaceBtn, incog, renameEl, keepEl } = els;

  // The active tab's source as a still-image File, or null on error (already notified).
  const resolveSource = async () => {
    try {
      const file = preview.tab() === 'url' ? await fetchUrlToFile(src.urlVal()) : src.chosenFile();
      if (!file) return null;
      // A GIF the dialog plays as a video gives the frame its Frame row picked (llm-chat.md §14.6).
      if (preview.isVideoSource() && isGifFile(file)) return await gifFrameFile(file, frameSeconds());
      return await toFrameIfVideo(file, frameSeconds());
    } catch (e) {
      notify(preview.tab() === 'url'
        ? `Could not load that URL — ${e.message}. Cross-origin URLs need CORS headers; try the extension or desktop app.`
        : `Could not capture a video frame — ${e.message}`, 'fail');
      return null;
    }
  };

  hereBtn.addEventListener('click', async () => {
    if (!src.hasSource()) return;
    const opts = openOpts();
    const resolved = await resolveSource();
    if (!resolved) return;
    const placed = incog.checked ? { address: null } : await placeNewImage(app, { address: target(), answered: true });
    if (!placed) return;
    openImageHere(app, resolved, incog.checked, placed.address, opts);
    close();
  });
  newTabBtn.addEventListener('click', async () => {
    if (!src.hasSource()) return;
    const opts = openOpts();
    const resolved = await resolveSource();
    if (!resolved) return;
    app.openImageNewTab(resolved, incog.checked, opts);
    close({ here: false });   // the image lands in the OTHER tab; this editor keeps its own state
  });
  replaceBtn.addEventListener('click', async () => {
    if (preview.tab() !== 'file' || !src.chosenFile() || !canReplace()) return;
    const resolved = await resolveSource();
    if (!resolved) return;
    replaceProjectImage(app, resolved, { rename: renameEl.checked, keepAnnotations: keepEl.checked });
    close();
  });
}
