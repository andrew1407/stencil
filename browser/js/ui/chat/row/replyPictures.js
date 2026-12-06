// A reply's pictures in its bubble (llm-chat.md §14): below the text, in reply order, each scaled to the
// bubble's width with Open & replace and Save a copy under it; a clip plays there (replyClip.js, §14.6) and
// its buttons take the current frame. Drawn from the decoded bytes the turn kept, never re-fetched.
import { icon } from '../../icons.js';
import { isClipType } from '../../../llm/replyImages.js';
import { replyClip } from './replyClip.js';

const PICTURE_BUTTONS = Object.freeze([
  { act: 'openReplace', glyph: 'swap', label: 'Open & replace', title: 'Make this picture the open image' },
  { act: 'saveCopy', glyph: 'duplicate', label: 'Save a copy', title: 'Save this picture as a new project, not opened' },
]);

const pictureButton = ({ act, glyph, label, title }, still, actions) => {
  const b = document.createElement('button');
  b.type = 'button';
  b.className = 'btn-icon-text chat-picture-cta';
  b.dataset.act = act;
  b.dataset.title = title;
  b.innerHTML = icon(glyph, { size: 13 });
  const text = document.createElement('span');
  text.textContent = label;
  b.appendChild(text);
  b.addEventListener('click', (e) => { e?.stopPropagation?.(); actions?.[act]?.(still()); });
  return b;
};

const pictureImg = (pic, i) => {
  const img = document.createElement('img');
  img.className = 'chat-reply-picture-img';
  img.src = pic.dataUrl;
  img.alt = `Picture ${i + 1} from the assistant`;
  img.width = pic.width;
  img.height = pic.height;
  return img;
};

// `actions` is replyPictureActions (pictureActions.js); without it the pictures show bare.
export const replyPicturesBox = (pictures, actions = null) => {
  const box = document.createElement('div');
  box.className = 'chat-reply-pictures';
  pictures.forEach((pic, i) => {
    const fig = document.createElement('figure');
    fig.className = 'chat-reply-picture';
    fig.dataset.picture = String(i);
    if (isClipType(pic.mediaType)) {
      fig._clip = replyClip(pic, i);
      fig.classList.add('chat-reply-clip');
      fig.append(...fig._clip.nodes);
    } else fig.appendChild(pictureImg(pic, i));
    if (actions) {
      const bar = document.createElement('div');
      bar.className = 'chat-reply-picture-actions';
      const still = () => (fig._clip ? fig._clip.still() : pic);
      for (const spec of PICTURE_BUTTONS) bar.appendChild(pictureButton(spec, still, actions));
      fig.appendChild(bar);
    }
    box.appendChild(fig);
  });
  box._release = () => { for (const fig of box.children) fig._clip?.release(); };
  return box;
};

// A row leaving the transcript lets its clips go.
export const releaseReplyPictures = (el) => el?.querySelector?.('.chat-reply-pictures')?._release?.();

// Built once per pictures array, right after the row's text node; a row that loses them loses the box.
export const syncReplyPictures = (el, textEl, row, actions = null) => {
  const pics = !row.pending && Array.isArray(row.pictures) ? row.pictures : [];
  const had = el.querySelector('.chat-reply-pictures');
  if (had && had._pictures === pics) return;
  had?._release?.();
  had?.remove();
  if (!pics.length) return;
  const box = Object.assign(replyPicturesBox(pics, actions), { _pictures: pics });
  textEl.after(box);
};

// Which picture a press landed on (a right-click on one saves that one), else the first.
export const pictureAt = (row, target) => {
  const fig = target?.closest?.('.chat-reply-picture');
  const i = fig ? Number(fig.dataset.picture) : 0;
  return row?.pictures?.[i] || row?.pictures?.[0] || null;
};

// What a menu acts on (§14.2, §14.6): the picture under `target`, else the row's first, and its current frame.
export const pictureHandleAt = (row, target) => {
  const pic = pictureAt(row, target);
  if (!pic) return null;
  const fig = target?.closest?.('.chat-reply-picture') || target?.closest?.('.chat-msg')?.querySelector?.('.chat-reply-picture');
  const clip = fig?._clip || null;
  return { pic, clip: isClipType(pic.mediaType), still: () => (clip ? clip.still() : pic) };
};
