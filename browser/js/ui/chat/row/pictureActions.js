// What a reply picture's buttons and its bubble's menu do (llm-chat.md §14): Open & replace through the
// editor's replace-image path, Save a copy at the open project's home, Save as project at a picked live
// destination — each a new project made by the transfer controller's savePicture, its notice naming where —
// and Download through the export service's download path. A clip's actions are handed its current frame.
import { notify } from '../../../utils.js';
import { openImageHere, replaceProjectImage } from '../../../core/launch/openFlow.js';
import { blobOfDataUrl } from '../../../core/project/store/thumbBlobs.js';
import { hostReadOnly } from '../../../core/app/viewerLock.js';
import { freeGeneratedName, generatedDescription, generatedName, homeDestination, pictureDestinations,
  pictureExtension, savedPictureNotice } from '../../../llm/generatedPictures.js';
import { joinedHost, serverUrls } from '../../pair/guest/target.js';

// §14.3's source: the open saved project's name, else the open image's base name, else nothing.
export const pictureSource = (app) => {
  const id = app.storage?.incognito || app.storage?.temporary ? null : app.activeProjectId;
  const meta = id != null ? app.storage.store.getMeta(id) : null;
  if (meta?.name) return { project: meta.name };
  return app.image ? { base: app.imageBaseName || '' } : {};
};

// §14.2: only what is live now — a connected server, and the host while this guest may write there.
export const liveDestinations = (app) => {
  const host = joinedHost(app);
  return pictureDestinations({
    servers: serverUrls(app).filter((u) => app.connections.state(u) === 'connected'),
    host: host && !hostReadOnly(app) && app.connections?.state(host.address) === 'connected'
      ? { address: host.address, name: host.peerName } : null,
  });
};

const fileOf = (pic, name) => {
  const blob = blobOfDataUrl(pic.dataUrl);
  return new File([blob], `${name}.${(blob.type.split('/')[1]) || 'png'}`, { type: blob.type || 'image/png' });
};

// The open picture replaced in place (name, id and home kept); with none open, a new image.
const openReplace = (app, pic) => {
  if (app.image) replaceProjectImage(app, fileOf(pic, app.imageBaseName || 'image'));
  else openImageHere(app, fileOf(pic, generatedName(pictureSource(app))));
};

const save = async (app, pic, dest, open = false) => {
  const from = pictureSource(app);
  try {
    const name = freeGeneratedName(generatedName(from), await app.projectTransfer.pictureNames(dest.address));
    await app.projectTransfer.savePicture({ dataUrl: pic.dataUrl, name, description: generatedDescription(from),
      width: pic.width, height: pic.height, address: dest.address, open });
    notify(savedPictureNotice(name, dest, open), 'ok');
  } catch (err) {
    notify(`Could not save the picture — ${err?.message || err}`, 'fail');
  }
};

// §14.2 Download: the bytes as they came under §14.3's name and the type's extension; no project is saved.
const download = (app, pic) => app.export.downloadBlob(blobOfDataUrl(pic.dataUrl),
  `${generatedName(pictureSource(app))}.${pictureExtension(pic.mediaType)}`);

export const replyPictureActions = (app) => ({
  destinations: () => liveDestinations(app),
  openReplace: (pic) => openReplace(app, pic),
  saveCopy: (pic) => save(app, pic, homeDestination(liveDestinations(app), app.remoteLink?.address), false),
  saveAs: (pic, dest, open = false) => save(app, pic, dest, open),
  download: (pic) => download(app, pic),
});
