// The assistant's open ops (llm-contract.md §8): a listed image or a URL handed to the editor —
// into the current editor tab in editor mode (`openHere`), else a fresh hand-off with the plan's
// page, crop and layout folded in.
import { fetchAsDataUrl, filenameFromUrl, openEditorTab, buildHandoff, resumeInOpenEditor } from '../../lib/stencil.js';
import { sourceOf, editableSrc } from '../../lib/image/model.js';
import { decodeSize } from '../../lib/image/rasterize.js';
import { translateOpenActions } from '../../llm/chatController.js';

// An entry's own dims, else its decoded size; 0 × 0 only means the crop translation warns.
const knownSize = async (entry, dataUrl) => {
  let width = entry.w || 0, height = entry.h || 0;
  if (!(width > 0 && height > 0)) {
    // Same two-step decode as the attach path (an SVG can't go through createImageBitmap).
    try {
      ({ width, height } = await decodeSize({ dataUrl }));
    } catch { /* dims stay unknown — crop translation will warn */ }
  }
  return { width, height };
};

export const createOpening = ({ getPageUrl, openHere, cachedSettings }) => {
  // In EDITOR mode the image imports INTO that tab (openHere, contract §8) — except a plan that
  // also asked for a filter/layout: the import message can't carry annotations.
  const openImage = async (action, entry) => {
    const src = editableSrc(entry);
    if (!src) throw new Error('this entry has no openable image source');
    // §8 open.mode "resume" focuses the editor tab ALREADY holding this image; requested edits
    // need a fresh hand-off, so they win over resume.
    const resume = action.mode === 'resume' && !(action.actions && action.actions.length);
    const extra = [];
    if (action.mode === 'resume' && !resume) {
      extra.push('The requested edits need a fresh editor hand-off — opened a copy instead of resuming');
    }
    if (resume && await resumeInOpenEditor({ source: sourceOf(entry), name: entry && entry.name })) {
      return extra;
    }
    const { page } = await cachedSettings();
    const dataUrl = await fetchAsDataUrl(src, { pageUrl: (entry && entry.resource) || getPageUrl() });
    const { width, height } = await knownSize(entry, dataUrl);
    const { launch, warnings: translated } = translateOpenActions(action.actions, { width, height });
    const warnings = extra.concat(translated);
    if (!launch.layout) {
      const landed = await openHere(entry, {
        incognito: !!action.incognito,
        crop: launch.crop || null,
        page: launch.page ? launch.page.size : '',
      });
      if (landed) return warnings;
    }
    const payload = buildHandoff(entry, {
      dataUrl, page, resource: (entry && entry.resource) || getPageUrl(),
      incognito: !!action.incognito, open: resume ? 'resume' : undefined,
    });
    if (launch.page) payload.page = launch.page;
    if (launch.crop) payload.crop = launch.crop;
    if (launch.layout) payload.layout = launch.layout;
    await openEditorTab(payload);
    return warnings;
  };

  // Editor mode imports into the current editor tab unless incognito was asked for — that always
  // needs a new incognito editor.
  const openUrlImage = async (action) => {
    const url = action.url;
    const dataUrl = await fetchAsDataUrl(url, { pageUrl: getPageUrl() });
    const entry = { kind: 'img', src: url, name: filenameFromUrl(url, 'image'), w: 0, h: 0 };
    const { page } = await cachedSettings();
    if (!action.incognito) {
      const landed = await openHere(entry, { incognito: false, crop: null, page: '' });
      if (landed) return;
    }
    const payload = buildHandoff(entry, { dataUrl, page, resource: getPageUrl(), incognito: !!action.incognito });
    await openEditorTab(payload);
  };

  return { openImage, openUrlImage };
};
