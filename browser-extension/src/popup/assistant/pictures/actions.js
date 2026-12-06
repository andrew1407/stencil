// What a reply picture's buttons and menu entries do (llm-chat.md §14.1–§14.2). The extension's
// local home is the Stencil editor: a picture goes there by the #stencil= hand-off, behind the
// current tab to save and in front to open; a server save is the project then its original.
import { openEditorTab } from '../../../lib/stencil.js';
import { connectionByUrl, createImageProject, uploadOriginal } from '../../../lib/connection/connections.js';
import { MSG } from '../../../lib/messages.js';
import {
  copyDestination, downloadFileName, generatedDescription, generatedName, pictureFileName, uniqueGeneratedName,
} from '../../../llm/replyPictures.js';
import { bytesOf } from './clipProbe.js';

// ms an unfinished download keeps its object URL before it is revoked regardless.
const DOWNLOAD_URL_TTL_MS = 60000;

// §14.2 Download through chrome.downloads (the panel's own path), else an <a download> where a
// page has no downloads API; the object URL is revoked once the download settles either way.
export const createDownloader = ({
  downloads = globalThis.chrome?.downloads, urlApi = globalThis.URL, doc = globalThis.document, ttlMs = DOWNLOAD_URL_TTL_MS,
} = {}) => async (picture, filename) => {
  const url = urlApi.createObjectURL(new Blob([bytesOf(picture.data)], { type: picture.mediaType }));
  let id = null;
  let timer = 0;
  const settle = (delta) => {
    if (delta && (delta.id !== id || !delta.state || delta.state.current === 'in_progress')) return;
    clearTimeout(timer);
    downloads?.onChanged?.removeListener(settle);
    urlApi.revokeObjectURL(url);
  };
  timer = setTimeout(settle, ttlMs);
  try {
    if (!downloads) {
      const a = doc.createElement('a');
      a.href = url;
      a.download = filename;
      a.click();
      return;
    }
    downloads.onChanged?.addListener(settle);
    id = await downloads.download({ url, filename });
  } catch (err) {
    settle();
    throw err;
  }
};
const extOf = (fileName) => fileName.slice(fileName.lastIndexOf('.') + 1);

// The fragment the editor opens a reply picture from: a fresh local project named `name`.
export const pictureHandoff = (picture, name, page = '') => ({
  dataUrl: picture.dataUrl,
  name: pictureFileName(name, picture.mediaType),
  page: { size: page },
  source: '',
  resource: '',
  incognito: false,
});

// `ask` is chrome.runtime.sendMessage; `getConnections`, `getEditorTabId` and `serverNames(url)` are the panel's.
export const createPictureActions = ({
  ask = (msg) => chrome.runtime.sendMessage(msg),
  getConnections = () => [],
  getEditorTabId = () => null,
  serverNames = () => [],
  getPage = async () => '',
  openTab = openEditorTab,
  fetchImpl,
  download = createDownloader(),
} = {}) => {
  // Every open editor shares one local store, so their project lists together are its names.
  const localNames = async () => {
    try {
      const res = await ask({ type: MSG.EDITOR_LIST, thumbnails: false });
      return (res && res.ok ? res.editors : []).flatMap((e) => (e.projects || []).map((p) => p.name));
    } catch {
      return [];
    }
  };

  const saveLocally = async (picture, origin, open) => {
    const name = uniqueGeneratedName(origin.name, await localNames());
    const description = generatedDescription(origin.name);
    await openTab(pictureHandoff(picture, name, await getPage()), description ? { active: open, query: { description } } : { active: open });
    return { name, where: 'locally' };
  };

  const saveToServer = async (picture, origin, url, open) => {
    const conn = connectionByUrl(getConnections(), url);
    if (!conn) throw new Error(`no saved connection for ${url}`);
    const name = uniqueGeneratedName(origin.name, serverNames(url));
    const size = { w: picture.width, h: picture.height };
    const project = await createImageProject(conn, { name, description: generatedDescription(origin.name), ...size }, fetchImpl);
    const ext = extOf(pictureFileName(name, picture.mediaType));
    await uploadOriginal(conn, project.id, { bytes: bytesOf(picture.data), ext, ...size }, fetchImpl);
    if (open) await openTab({ server: { url: conn.url, id: project.id }, name, incognito: false }, { active: true });
    return { name, where: `on ${new URL(conn.url).host}`, projectId: project.id };
  };

  // §14.2: `destination` from pictureDestinations; `open` opens the saved project where it was saved.
  const saveTo = (picture, origin, destination, { open = false } = {}) => (destination.kind === 'server'
    ? saveToServer(picture, origin || {}, destination.url, open)
    : saveLocally(picture, origin || {}, open));

  // §14.1 Save a copy: beside the original, locally when it has no server home; never opened.
  const saveCopy = (picture, origin) => saveTo(picture, origin, copyDestination(origin, getConnections()));

  // §14.1 Open & replace: into the project of the editor this panel stands on (a blank one takes it
  // as new), else a fresh editor; `source: ''` keeps the bytes out of the project's provenance.
  const openReplace = async (picture, origin) => {
    const name = generatedName(origin && origin.name);
    const tabId = getEditorTabId();
    if (tabId != null) {
      const image = { name: pictureFileName(name, picture.mediaType), kind: 'img', src: picture.dataUrl, source: '' };
      const importAs = (mode) => ask({ type: MSG.EDITOR_IMPORT, tabId, image, resource: '', incognito: false, mode });
      let res = await importAs('ask');
      if (res && !res.ok && res.needsChoice) res = await importAs('replace');
      if (res && res.ok) {
        await ask({ type: MSG.EDITOR_FOCUS_TAB, tabId });
        return { name: res.projectName || name, where: 'in the open editor' };
      }
    }
    await openTab(pictureHandoff(picture, name, await getPage()), { active: true });
    return { name, where: 'in a new editor' };
  };

  // §14.2: the bytes as they came (a clip's frame arrives here as its PNG), named by §14.3.
  const downloadPicture = async (picture, origin) => {
    const name = downloadFileName(generatedName(origin && origin.name), picture.mediaType);
    await download(picture, name);
    return { name, where: '' };
  };

  return { saveTo, saveCopy, openReplace, download: downloadPicture };
};
