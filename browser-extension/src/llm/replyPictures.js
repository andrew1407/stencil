// What a reply picture is called, where it may be saved and what its menu offers (llm-chat.md §14);
// pure, so the panel's actions and the tests share one rule. The browser's freeProjectName
// (browser/js/llm/projectNames.js) is the same suffix rule; the desktop's is uniqueLocalProjectName.
import { REPLY_IMAGES } from './replyImages.js';

export const REPLY_PICTURE_MAX_SIDE = REPLY_IMAGES.maxSide;

// §14 warning line; '' when nothing was dropped.
export const droppedPicturesText = (n) => {
  const count = Number(n) || 0;
  if (count <= 0) return '';
  return count === 1
    ? '1 picture from the model was dropped (unsupported or too large)'
    : `${count} pictures from the model were dropped (unsupported or too large)`;
};

// `wanted`, else `wanted 2`, `wanted 3`… — the first name `taken` refuses.
export const freeProjectName = (wanted, taken) => {
  if (!taken(wanted)) return wanted;
  for (let n = 2; n < 1000; n++) {
    const candidate = `${wanted} ${n}`;
    if (!taken(candidate)) return candidate;
  }
  return wanted;
};

const baseName = (name) => {
  const s = String(name || '').trim();
  const dot = s.lastIndexOf('.');
  return dot > 0 ? s.slice(0, dot) : s;
};

// §14.3: what the turn was about names the picture; '' origin means nothing was.
export const generatedName = (origin) => (baseName(origin) ? `${baseName(origin)} (generated)` : 'Generated image');
export const generatedDescription = (origin) => (baseName(origin) ? `Generated from "${baseName(origin)}"` : '');

// A name free among `known` (case-insensitive, as project names compare).
export const uniqueGeneratedName = (origin, known = []) => {
  const taken = new Set(known.map((n) => String(n || '').toLowerCase()));
  return freeProjectName(generatedName(origin), (n) => taken.has(n.toLowerCase()));
};

const EXT = { 'image/png': 'png', 'image/jpeg': 'jpg', 'image/webp': 'webp', 'image/gif': 'gif', 'video/mp4': 'mp4', 'video/webm': 'webm' };
// The editor names a handed-off image after its file's base name, so the extension rides on it.
export const pictureFileName = (name, mediaType) => `${name}.${EXT[mediaType] || 'png'}`;

// §14.2 Download: the same name, with what a file system refuses (or a leading dot) made safe.
export const downloadFileName = (name, mediaType) => pictureFileName(
  String(name || '').replace(/[\\/:*?"<>|\x00-\x1f]/g, '_').replace(/^[.\s]+/, '').trim() || 'Generated image', mediaType);

const hostOf = (url) => {
  try { return new URL(url).host; } catch { return String(url || ''); }
};

// §14.2: Locally, then each saved server; a destination that is not live is absent.
export const pictureDestinations = (connections = []) => [
  { kind: 'local', label: 'Locally' },
  ...connections.filter((c) => c && c.url).map((c) => ({ kind: 'server', url: c.url, label: hostOf(c.url) })),
];

// §14.2/§14.6: a picture's one download, a clip's two (the clip, then the frame on screen).
const downloadEntries = (clip) => (clip
  ? [{ id: 'downloadVideo', label: 'Download video', icon: 'download', download: 'clip' },
    { id: 'downloadFrame', label: 'Download current frame', icon: 'download', download: 'frame' }]
  : [{ id: 'download', label: 'Download picture', icon: 'download', download: 'picture' }]);

// The entries a pictured bubble's menu gains above its own: the downloads, then the two saves —
// plain actions when the only destination is local, a submenu of destinations otherwise.
export const pictureMenuEntries = (destinations = [{ kind: 'local', label: 'Locally' }], { clip = false } = {}) => {
  const entry = (id, label, open) => (destinations.length > 1
    ? { id, label, icon: open ? 'external' : 'save', open, children: destinations }
    : { id, label, icon: open ? 'external' : 'save', open, destination: destinations[0] || { kind: 'local', label: 'Locally' } });
  return [
    ...downloadEntries(clip),
    entry('save', 'Save image as project', false),
    entry('saveOpen', 'Save image as project and open', true),
  ];
};

// The origin's home when it names a saved server, else local (§14.1 Save a copy).
export const copyDestination = (origin, connections = []) => {
  const url = origin && origin.serverUrl;
  const conn = url ? connections.find((c) => c && c.url === url) : null;
  return conn ? { kind: 'server', url: conn.url, label: hostOf(conn.url) } : { kind: 'local', label: 'Locally' };
};
