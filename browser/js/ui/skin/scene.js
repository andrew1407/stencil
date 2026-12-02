// The picture an empty editor gets with a skin's word: leave incognito, load the skin's image under its
// own name and lay the word over it as one step, or reopen the local project the skin named before.
// Desktop twin: ThemePainter::skinScene.
import { waitForImage, loadImageFromFile } from '../../core/image/loadFlow.js';

// `scene`: { imageName, projectName, image: { width, height }, blob(), wordLines(w, h) }.
export const createSkinScene = async (app, scene) => {
  if (app.storage?.incognito) {
    app.storage.incognito = false;
    app.updateIncognitoUI?.();
  }
  if (app.imageFilter && app.imageFilter !== 'none') app.settings?.setImageFilter?.('none');
  const previous = app.image;
  const blob = await scene.blob();
  const { width, height } = scene.image;
  // The file's name seeds the image base name, and that names the project (core/image/loadFlow.js);
  // the word rides the load, so the picture never paints without it.
  const firstStep = { imageWidth: width, imageHeight: height, lines: scene.wordLines(width, height) };
  loadImageFromFile(app, new File([blob], scene.imageName, { type: 'image/png' }), { firstStep });
  await waitForImage(app, { previous });
  return !!app.image && app.image !== previous;
};

// The local (never server-linked) project named `projectName`, reopened; false without one.
export const openSkinProject = (app, projectName) => {
  const want = projectName.toLowerCase();
  const meta = (app.storage?.store?.list?.() || [])
    .find((m) => !m.remoteId && String(m.name || '').trim().toLowerCase() === want);
  return !!meta && !!app.projectTransfer.switchToProject(meta.id);
};

// A scene with a `version` (retrowave's) remembers the project it made and for which picture: it reopens that one only,
// so a newer picture is painted fresh under the same name and an older project stays as the user left it.
const RECORD_PREFIX = 'drawingApp_skinScene_';
const readRecord = (name) => { try { return JSON.parse(localStorage.getItem(RECORD_PREFIX + name) || 'null'); } catch { return null; } };
const writeRecord = (name, rec) => { try { localStorage.setItem(RECORD_PREFIX + name, JSON.stringify(rec)); } catch { /* storage blocked: made afresh next time */ } };
const recordedProject = (app, scene) => {
  const rec = readRecord(scene.projectName);
  if (rec?.version !== scene.version) return null;
  return (app.storage?.store?.list?.() || []).some((m) => m.id === rec.id && !m.remoteId) ? rec.id : null;
};

const settleVersioned = async (app, scene) => {
  const id = recordedProject(app, scene);
  if (id != null && app.projectTransfer?.switchToProject?.(id)) { await waitForImage(app, { timeoutMs: 3000 }); return; }
  if (await createSkinScene(app, scene) && app.activeProjectId != null) {
    writeRecord(scene.projectName, { id: app.activeProjectId, version: scene.version });
  }
};

// For an empty editor (ui/skin/session.js). A reopened project decodes its picture too, so either way the caller waits.
export const settleSkinScene = async (app, scene) => {
  if (scene.version != null) await settleVersioned(app, scene);
  else if (openSkinProject(app, scene.projectName)) await waitForImage(app, { timeoutMs: 3000 });
  else await createSkinScene(app, scene);
};

// A painted picture as a PNG blob, the way a blank page reaches the load path (core/image/blankImage.js).
export const paintedBlob = ({ width, height }, paint, name) => new Promise((resolve, reject) => {
  const canvas = document.createElement('canvas');
  canvas.width = width;
  canvas.height = height;
  paint(canvas.getContext('2d'));
  canvas.toBlob((blob) => (blob ? resolve(blob) : reject(new Error(`${name}: the picture did not encode`))), 'image/png');
});
