// A reply's pictures in the chat (llm-chat.md §14): decoded under replyImages.maxSide, the dropped line,
// the §14.3 names and description, and the §14.2 destinations a picture is saved to. Pure but for
// measureReplyPicture, the browser's decode.
import { REPLY_IMAGES, isClipType } from './replyImages.js';
import { freeProjectName } from './projectNames.js';
import { measureReplyClip } from './replyClips.js';

export const GENERATED_IMAGE = 'Generated image';

// §14: one line however many were dropped, its count spelled per case.
export const droppedPicturesNote = (n) => (n > 0
  ? `${n} picture${n === 1 ? '' : 's'} from the model ${n === 1 ? 'was' : 'were'} dropped (unsupported or too large)`
  : '');

const bytesOf = (b64) => Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));

// The browser's decode: its natural size, the bitmap closed at once; a clip's frame size by playing it (§14.6).
export const measureReplyPicture = async ({ mediaType, data }) => {
  const blob = new Blob([bytesOf(data)], { type: mediaType });
  if (isClipType(mediaType)) return measureReplyClip(blob);
  const bmp = await createImageBitmap(blob);
  try { return { width: bmp.width, height: bmp.height }; } finally { bmp.close?.(); }
};

// §6.6 images → the bubble's pictures; one that does not decode, or decodes past `maxSide`, is counted instead.
export const settleReplyPictures = async (images = [], measure = measureReplyPicture, maxSide = REPLY_IMAGES.maxSide) => {
  const pictures = [];
  let dropped = 0;
  for (const img of images) {
    let size = null;
    try { size = await measure(img); } catch { size = null; }
    const { width = 0, height = 0 } = size || {};
    if (!(width > 0 && height > 0) || width > maxSide || height > maxSide) { dropped += 1; continue; }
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
