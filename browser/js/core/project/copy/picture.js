// A picture saved as a NEW project (llm-chat.md §14): a fresh row from its bytes alone, made locally or
// on a server or a paired host the way a copy is, then opened where it was saved when asked. The open
// project is untouched; the name and description come in already settled.
import { PROJECT_ACTION } from '../../../worker/messages.js';
import { requireConnection, createRemoteProject } from '../../remote/link.js';
import { assertHostWritable } from '../../app/viewerLock.js';
import { blobOfDataUrl } from '../store/thumbBlobs.js';
import { copyPayload } from './scope.js';
import { serverNames } from './server.js';
import { openSavedCopy } from './open.js';

// The names a new project at `address` (null: this browser) must not take.
export const pictureNames = async (c, address = null) =>
  (address ? await serverNames(c, address) : c.storage.store.list()).map((m) => m?.name || '');

const extOf = (blob) => (blob.type && blob.type.split('/')[1]) || 'png';

const saveLocal = (c, { dataUrl, name, description, width, height }, ext) => {
  const id = c.storage.store.createId();
  const src = { meta: {}, payload: { image: dataUrl, layout: { imageBaseName: name, imageExt: ext } } };
  const { meta, payload } = copyPayload(src, 'image', { id, name });
  c.storage.store.upsert({ ...meta, description, imageW: width, imageH: height }, payload);
  c.tabs.projectsChanged({ id, action: PROJECT_ACTION.UPDATED });
  return id;
};

const saveRemote = async (c, { name, description, width, height, address }, blob, ext) => {
  assertHostWritable(c.host, address);
  const conn = requireConnection(c.getConnections(), address);
  const link = await createRemoteProject(conn, {
    name, description, bytes: new Uint8Array(await blob.arrayBuffer()), ext, w: width, h: height,
  });
  c.tabs.projectsChanged({ action: PROJECT_ACTION.UPDATED });
  return link;
};

// Resolves to the new local id, or the server project's remote id.
export const savePicture = async (c, { dataUrl, name, description = '', width = 0, height = 0, address = null, open = false }) => {
  const blob = blobOfDataUrl(dataUrl);
  const call = { dataUrl, name, description, width, height, address };
  const target = address ? await saveRemote(c, call, blob, extOf(blob)) : saveLocal(c, call, extOf(blob));
  await openSavedCopy(c, { open: open ? 'here' : 'none', onServer: !!address }, target, name);
  return address ? target.remoteId : target;
};
