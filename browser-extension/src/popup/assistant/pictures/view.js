// A reply's pictures in its bubble (llm-chat.md §14): decoded once, those past
// replyImages.maxSide or maxPixels, or undecodable, dropped and counted, each drawn bubble-wide under the
// text with Open & replace and Save a copy beneath it — a clip playing with its frame controls (§14.6).
import { icon } from '../../../lib/icons.js';
import { setTip } from '../../../lib/tip/tip.js';
import { decodeSize } from '../../../lib/image/rasterize.js';
import { REPLY_PICTURE_MAX_SIDE } from '../../../llm/replyPictures.js';
import { isClipType, pastReplyImageSize } from '../../../llm/replyImages.js';
import { probeClip } from './clipProbe.js';
import { clipMedia } from './clipMedia.js';
import { mountClip } from './clipPlayer.js';

// A clip keeps its timeline (`seconds`, a GIF's `delays`) and is marked `clip`.
const decodeOne = async (image, { decode, probe, maxSide }) => {
  const dataUrl = `data:${image.mediaType};base64,${image.data}`;
  try {
    const clip = isClipType(image.mediaType);
    const size = clip ? await probe(image, { maxSide }) : await decode({ dataUrl });
    const { width, height } = size || {};
    if (!(width > 0 && height > 0) || pastReplyImageSize(width, height, maxSide)) return null;
    const base = { mediaType: image.mediaType, data: image.data, dataUrl, width, height };
    return clip ? { ...base, clip: true, seconds: size.seconds || 0, ...(size.delays ? { delays: size.delays } : {}) } : base;
  } catch {
    return null;
  }
};

// Every round of the turn (a continuation is one more), in place: `pictures` kept, `dropped` grown.
export const preparePictures = async (result, { decode = decodeSize, probe = probeClip, maxSide = REPLY_PICTURE_MAX_SIDE } = {}) => {
  for (let r = result; r; r = r.continuation) {
    const decoded = await Promise.all((r.images || []).map((img) => decodeOne(img, { decode, probe, maxSide })));
    r.pictures = decoded.filter(Boolean);
    r.dropped = (r.dropped || 0) + decoded.length - r.pictures.length;
  }
  return result;
};

const actionButton = (doc, glyph, label, tip, run) => {
  const b = doc.createElement('button');
  b.type = 'button';
  b.className = 'mini btn-icon-text chat-picture-btn';
  b.innerHTML = icon(glyph, { size: 12 });   // fixed glyph, never user data
  b.append(doc.createTextNode(label));
  setTip(b, tip);
  b.addEventListener('click', (e) => { e.stopPropagation(); run(); });
  return b;
};

const stillNode = (doc, p) => {
  const img = doc.createElement('img');
  img.className = 'chat-picture-img';
  img.alt = 'Picture from the assistant';
  img.width = p.width;
  img.height = p.height;
  img.src = p.dataUrl;
  return img;
};

// `onOpen(picture)` and `onSave(picture)` are the two §14.1 actions; `onClip(picture, player)`
// hears each clip mounted, whose `still()` a clip's actions take and whose `dispose()` stops it.
export const appendPictures = (bubble, pictures, { onOpen, onSave, onClip = () => {}, doc = document, makeMedia = clipMedia }) => {
  if (!pictures || !pictures.length) return null;
  const wrap = doc.createElement('div');
  wrap.className = 'chat-pictures';
  pictures.forEach((p, i) => {
    const fig = doc.createElement('div');
    fig.className = 'chat-picture';
    fig.dataset.index = String(i);
    if (p.clip) onClip(p, mountClip(fig, p, { makeMedia, doc }));
    else fig.append(stillNode(doc, p));
    const row = doc.createElement('div');
    row.className = 'chat-picture-actions';
    row.append(
      actionButton(doc, 'swap', 'Open & replace', `Open this ${p.clip ? 'frame' : 'picture'} in the Stencil editor`, () => onOpen(p)),
      actionButton(doc, 'duplicate', 'Save a copy', `Save this ${p.clip ? 'frame' : 'picture'} as a new project`, () => onSave(p)),
    );
    fig.append(row);
    wrap.appendChild(fig);
  });
  bubble.classList.add('msg-pictured');
  bubble.insertBefore(wrap, [...bubble.children].find((c) => c.classList.contains('msg-menu-btn')) || null);
  return wrap;
};

// The picture a menu was opened on (right-click on one), else the first.
export const pictureAt = (pictures, target) => {
  const fig = target && target.closest ? target.closest('.chat-picture') : null;
  const i = fig ? Number(fig.dataset.index) : 0;
  return (pictures && (pictures[i] || pictures[0])) || null;
};
