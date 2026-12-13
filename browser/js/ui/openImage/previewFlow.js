// What the Open-Image preview shows and when it decodes: the arriving media, the visibility
// sync and the load path. Part of ui/openImage/tabs.js, which owns the tabs and their memory.
import { loadMediaCors, canReadPixels } from '../canvas/mediaCors.js';
import { fetchUrlToFile } from '../../net/mediaFetch.js';
import { isLandscapeOrientation } from '../../core/parse/cropGeometry.js';
import { onWindowResize } from '../../utils.js';
import { isGifFile, isGifUrl } from '../../core/export/gifFrames.js';

// The picture never grows past this share of the window (desktop previewFitBox), nor past the
// modal's ceiling (modalShell.css .app-modal max-height) less its chrome at full height.
const PREVIEW_MAX_SHARE = 0.6;
const PREVIEW_MIN_H = 160;
const MODAL_CEILING_PX = 760, MODAL_CEILING_SHARE = 0.82, MODAL_CHROME_PX = 380;

// A GIF player takes the bytes, a <video> the URL; a GIF whose bytes never came has nothing to play.
const loadClip = (el, url, sameOrigin, blob) => {
  if (!el.loadBlob) loadMediaCors(el, url, sameOrigin);
  else if (blob) el.loadBlob(blob);
  else el.dispatchEvent(new Event('error'));
};

// A remote clip fetched once to scrub locally; the tab's next source, a reset or the close aborts it (mediaPairs.js).
const downloadClip = (st, key, video) => {
  const download = st.download = new AbortController();
  const current = () => !download.signal.aborted && st.loading === key;   // the user moved on while it downloaded
  fetchUrlToFile(st.src, { signal: download.signal })
    .then((f) => {
      if (!current()) return;
      st.download = null;
      st.objectUrl = URL.createObjectURL(f);
      loadClip(video, st.objectUrl, true, f);
    })
    .catch(() => { if (current()) loadClip(video, st.src, false, null); });
};

export function createPreviewFlow(ctx) {
  const { els, src, cropState, crop, cropRows, dust, frame, pairs, memo, refresh,
    tab, ready, setReady, previewReady, isVideoSource, sourceKey, urlPreviewShown, restoreCropFor } = ctx;
  const { previewWrap, statusEl, cropStage, cropRow, cropToggle, scrubEl } = els;

  const mediaDecoded = (el, { width, height }) => {
    if (!width || !height) return;
    if (width !== cropState.iw || height !== cropState.ih) restoreCropFor(width, height);
    setReady(true); memo.seen[tab()] = pairs.st().loading;
    memo.ready[tab()] = true;
    // Cropping reads the frame back, so it needs pixels the host actually let us read.
    pairs.st().pixelsReadable = canReadPixels(el);
    syncPreview(); refresh();
    crop.computeScale();
    dust.gather();
    if (!cropToggle.checked) return;
    if (cropState.rect.width < 1) crop.recenter();
    else crop.render();
  };

  // The picture gives up height before the modal's body scrolls (desktop previewCapH). No row is
  // measured, so a row mid-reveal cannot move the picture.
  const fitPreviewCap = () => {
    if (typeof window === 'undefined') return;
    const ceiling = Math.min(window.innerHeight * MODAL_CEILING_SHARE, MODAL_CEILING_PX) - MODAL_CHROME_PX;
    const cap = Math.max(PREVIEW_MIN_H, Math.floor(Math.min(window.innerHeight * PREVIEW_MAX_SHARE, ceiling)));
    for (const m of [pairs.img(), pairs.video()]) m.style.maxHeight = cap + 'px';
  };
  onWindowResize(() => { if (previewWrap.style.display !== 'none') syncPreview(); });

  const syncPreview = () => {
    const show = previewReady() && ready();
    // The picture may outlive its liveness (urlPreviewShown) while its URL is corrected —
    // only ON the url tab, or it leaks onto file/blank after a switch.
    const willShow = show || (tab() === 'url' && urlPreviewShown() && ready());
    previewWrap.style.display = willShow ? '' : 'none';
    if (previewReady() && !ready()) statusEl.textContent = 'Loading…';
    else if (statusEl.textContent === 'Loading…') statusEl.textContent = '';
    // The crop CHOICE belongs to the picture on screen, not the typed text: editing a URL leaves
    // the old picture up (willShow), and opening re-resolves the typed url and crops that.
    cropRow.style.display = willShow ? '' : 'none';
    cropToggle.disabled = !pairs.st().pixelsReadable;
    if (cropToggle.disabled) cropToggle.checked = false;
    cropRows.syncCropUi(willShow && cropToggle.checked);
    const video = pairs.st().isVideo;
    // ONE stage, holding whichever media this source is: nothing appears or leaves, so nothing has
    // an arrival to play (desktop twin: syncCropStage).
    if (willShow) {
      pairs.show(video);
      cropStage.style.display = '';
      fitPreviewCap();
    }
    if (!show) { crop.hide(); cropRows.hideDims(); return; }
    const cropping = cropToggle.checked;
    scrubEl.parentElement.style.display = video ? 'flex' : 'none';   // the play/pause + scrub row
    if (video) frame.syncScrub();
    if (!cropping) {
      crop.hide();
    } else if (cropState.iw && cropState.ih) {
      // Loaded before Crop was ticked (no rect fitted yet): fit one now.
      crop.computeScale();
      if (cropState.rect.width < 1) {
        cropState.landscape = isLandscapeOrientation(cropState.iw, cropState.ih);
        crop.recenter();
      } else crop.render();
    }
    cropRows.syncDimsRow(cropping);
  };

  // A URL loads straight into the element (display never taints, unlike a canvas readback).
  // Always decodes; showTabPreview below skips it when the tab's source is unchanged.
  const loadPreviewMedia = (replacing = false) => {
    // Swapping the SOURCE blows the old picture away first, so the two never cross-fade (desktop
    // twin: scatterPreviewDust). A tab switch swaps nothing, so it never plays.
    if (replacing && ready() && pairs.st().loading !== sourceKey()) {   // the same source again swaps nothing
      dust.scatter(pairs.cropMedia(), pairs.mediaPixels());
      // The OLD crop rect belongs to the OLD pixels, so it is cleared instantly — no flight of
      // its own — the moment the picture goes.
      crop.hide();
      cropRows.hideAll();
      dust.queueArrival(() => loadPreviewMedia(false));
      return;
    }
    // Nothing to load on THIS tab (Blank, an unpreviewed URL): its pair keeps what it has.
    if (!previewReady()) { setReady(false); syncPreview(); return; }
    const st = pairs.st(), pair = pairs.pairFor(tab()), key = sourceKey();
    // The pair already holds this very source: nothing to fetch, nothing to re-decode.
    if (st.loading === key && memo.seen[tab()] === key) { syncPreview(); return; }
    pairs.revoke(st);
    pairs.stopClips(tab());
    cropState.iw = cropState.ih = 0;
    setReady(false);
    crop.hide();
    cropRows.hideAll();
    st.loading = key;
    st.pending = false;
    st.isVideo = isVideoSource();
    const file = tab() === 'file' ? src.chosenFile() : null;
    st.isGif = st.isVideo && (file ? isGifFile(file) : isGifUrl(src.urlVal()));
    st.src = file ? (st.objectUrl = URL.createObjectURL(file)) : src.urlVal();
    const clip = pairs.clipFor(tab());
    dust.preVeilIfNew(st.isVideo ? clip : pair.img);
    if (st.isVideo && !file) {
      // A REMOTE video answers every seek with a range request, about a second per frame off a CDN,
      // so the clip is fetched once and scrubbed locally, as the desktop's MediaLoader does.
      pair.img.removeAttribute('src');
      downloadClip(st, key, clip);
      syncPreview();
      return;
    }
    if (st.isVideo) {
      loadClip(clip, st.src, !!file, file);
      pair.img.removeAttribute('src');
    } else loadMediaCors(pair.img, st.src, !!file);
    syncPreview();
  };

  // cropState is ONE crop box, whichever tab owns it: a tab re-shown without a fresh decode must
  // first bring it back to its own picture, or the other tab's rect is drawn mis-scaled.
  const reconcileCropWithLiveMedia = () => {
    const px = pairs.mediaPixels();
    if (px.width && px.height && (px.width !== cropState.iw || px.height !== cropState.ih)) {
      restoreCropFor(px.width, px.height);
    }
  };
  const showTabPreview = () => {
    const st = pairs.st(), key = sourceKey();
    // Decoded while this tab was away: it lands now, exactly as if it had just arrived.
    if (st.pending) {
      st.pending = false;
      if (st.isVideo) frame.syncFrameBounds();
      mediaDecoded(pairs.cropMedia(), pairs.mediaPixels());
      return;
    }
    if (key && key === st.loading) {
      if (st.isVideo) frame.syncFrameBounds();
      reconcileCropWithLiveMedia();
      syncPreview();
      return;
    }
    // The URL text moved on while this tab was away: coming back still shows what it was showing
    // (desktop twin: applyMode's stale restore).
    if (tab() === 'url' && urlPreviewShown() && memo.ready.url && st.loading === memo.seen.url) {
      setReady(true);
      reconcileCropWithLiveMedia();
      syncPreview();
      return;
    }
    loadPreviewMedia();
  };

  return { mediaDecoded, syncPreview, loadPreviewMedia, showTabPreview };
}
