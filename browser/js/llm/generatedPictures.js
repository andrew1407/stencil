// A reply's pictures in the chat (llm-chat.md §14): decoded under replyImages.maxSide and maxPixels, the dropped line,
// the §14.3 names and description, and the §14.2 destinations a picture is saved to. Pure but for
// measureReplyPicture, the browser's measure.
import { REPLY_IMAGES, isClipType, pastReplyImageSize } from './replyImages.js';
import { freeProjectName } from './projectNames.js';
import { measureReplyClip } from './replyClips.js';

export const GENERATED_IMAGE = 'Generated image';

// §14: one line however many were dropped, its count spelled per case.
export const droppedPicturesNote = (n) => (n > 0
  ? `${n} picture${n === 1 ? '' : 's'} from the model ${n === 1 ? 'was' : 'were'} dropped (unsupported or too large)`
  : '');

const bytesOf = (b64) => Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));

// A still's natural size off an <img>: the header is read and no pixel decoded until something draws it,
// where a bitmap decodes the whole picture before `maxSide` can refuse it.
const measureStill = (blob) => new Promise((resolve, reject) => {
  const url = URL.createObjectURL(blob);
  const img = new Image();
  const settle = (size) => {
    URL.revokeObjectURL(url);
    if (size) resolve(size); else reject(new Error('the picture does not decode'));
  };
  img.onload = () => settle({ width: img.naturalWidth, height: img.naturalHeight });
  img.onerror = () => settle(null);
  img.src = url;
});

// The browser's measure: a still's natural size; a clip's frame size by playing it (§14.6).
export const measureReplyPicture = async ({ mediaType, data }, maxSide = REPLY_IMAGES.maxSide) => {
  const blob = new Blob([bytesOf(data)], { type: mediaType });
  return isClipType(mediaType) ? measureReplyClip(blob, maxSide) : measureStill(blob);
};

// §6.6 images → the bubble's pictures; one that does not decode, or decodes past `maxSide` or maxPixels, is counted instead.
export const settleReplyPictures = async (images = [], measure = measureReplyPicture, maxSide = REPLY_IMAGES.maxSide) => {
  const pictures = [];
  let dropped = 0;
  for (const img of images) {
    let size = null;
    try { size = await measure(img, maxSide); } catch { size = null; }
    const { width = 0, height = 0 } = size || {};
    if (!(width > 0 && height > 0) || pastReplyImageSize(width, height, maxSide)) { dropped += 1; continue; }
    pictures.push({ dataUrl: `data:${img.mediaType};base64,${img.data}`, mediaType: img.mediaType, width, height });
  }
  return { pictures, dropped };
};

// §14.2 Download: the type's extension (a clip's current frame is a PNG).
const EXTENSIONS = Object.freeze({ 'image/png': 'png', 'image/jpeg': 'jpg', 'image/webp': 'webp', 'image/gif': 'gif',
  'video/mp4': 'mp4', 'video/webm': 'webm' });
export const pictureExtension = (mediaType) => EXTENSIONS[mediaType] || 'png';

// §14.3: `project` is the open saved project's name, `base` an unsaved image's base name.
const sourceOf = ({ project = '', base = '' } = {}) => String(project || base || '').trim();
export const generatedName = (from) => (sourceOf(from) ? `${sourceOf(from)} (generated)` : GENERATED_IMAGE);
export const generatedDescription = (from) => (sourceOf(from) ? `Generated from "${sourceOf(from)}"` : '');
// Free among `names` by the store's rule: trimmed and case-insensitive.
export const freeGeneratedName = (wanted, names = []) => {
  const taken = new Set(names.map((n) => String(n ?? '').trim().toLowerCase()));
  return freeProjectName(wanted, (n) => taken.has(n.trim().toLowerCase()));
};

const hostOf = (url) => String(url || '').replace(/^https?:\/\//i, '').replace(/\/+$/, '');
export const LOCAL_DESTINATION = Object.freeze({ kind: 'local', address: null, label: 'Locally' });

// §14.2: Locally, each live server, then the paired host (a guest's, while it may write there); none absent is listed.
export const pictureDestinations = ({ servers = [], host = null } = {}) => [
  LOCAL_DESTINATION,
  ...servers.map((url) => ({ kind: 'server', address: url, label: hostOf(url) || url })),
  ...(host?.address ? [{ kind: 'host', address: host.address, label: host.name || 'Paired host' }] : []),
];

// §14.1 Save a copy: the open project's home when it is a live destination, else local.
export const homeDestination = (destinations, address = null) =>
  (address && destinations.find((d) => d.address === address)) || LOCAL_DESTINATION;

// The notice that names what was saved and where.
export const savedPictureNotice = (name, dest, open = false) => {
  const where = dest.kind === 'local' ? 'locally' : `on ${dest.kind === 'host' ? 'the host ' : ''}${dest.label}`;
  return `${open ? 'Saved and opened' : 'Saved'} “${name}” ${where}`;
};
