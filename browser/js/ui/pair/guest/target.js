// The paired host as a place to keep work (contract §6a): its name where a server picker lists
// it, the question a guest's new image, frame or blank asks, and the rule that only the host
// replaces or removes what the host owns. Desktop twin: desktop/src/app/pair/PairTarget.cpp.
import { isPairAddress } from '../../../core/connection/urlRules.js';
import { newEditor, openImageHere } from '../../../core/launch/openFlow.js';
import { loadOverCurrent } from '../../../core/image/loadFlow.js';
import { hostReadOnly, viewerRefuses } from '../../../core/app/viewerLock.js';

// The pairing this tab joined as a guest, or null.
export const joinedHost = (app) => {
  const s = app.pairing?.state;
  return s?.role === 'guest' && s.status === 'joined' ? s : null;
};

// The editor shows one of the host's projects.
export const hostOwns = (app) => {
  const s = joinedHost(app);
  return !!s && app.remoteLink?.address === s.address;
};

export const isHostAddress = (app, url) => !!url && joinedHost(app)?.address === url;

// Real servers only: a pairing's address is never a server.
export const serverUrls = (app) => (app.connections?.urls || []).filter((u) => !isPairAddress(u));

// What a "save to" picker offers: the servers, and the host while this tab is its guest (not its viewer).
export const targetUrls = (app) => (app.connections?.urls || []).filter((u) => !isPairAddress(u) || (isHostAddress(app, u) && !hostReadOnly(app)));
export const targetLabel = (app, url) => (isHostAddress(app, url) ? `Host · ${joinedHost(app).peerName || 'paired Stencil'}` : url);
// Where a linked project's other copy stays once its local one is removed: a pair address is never shown.
export const staysWhere = (address) => (isPairAddress(address) ? 'with the paired host' : `on the server ${address}`);
// A row badge for a project from a paired host: its name while joined, else a plain word.
export const hostBadgeLabel = (app, url) => (isHostAddress(app, url) ? targetLabel(app, url) : 'Paired host');

// fillTargetSelect's choices: a guest's picker starts on its host.
export const pickerOf = (app) => ({ urls: targetUrls(app), label: (u) => targetLabel(app, u), pick: hostReadOnly(app) ? '' : joinedHost(app)?.address || '' });

// Where a new image goes: a guest is asked unless `answered` (a picker chose `address`) or it views (it
// stays here). `fresh`: the editor was cleared so the image starts its own project, never the host's.
// Any other image over an open one passes `confirmReplace()`. Undefined: backed out, or refused.
export const placeNewImage = async (app, { address = null, answered = false, confirmReplace = null } = {}) => {
  const s = joinedHost(app);
  let where = address;
  if (where && viewerRefuses(app, { address: where })) return undefined;
  if (s && !answered && !where && !hostReadOnly(app)) {
    const pick = await app.askAlt(`You are paired with “${s.peerName || 'a host'}”. Keep the new image on the host, where its guests see it, or on this device only?`,
      { title: 'Save the new image', confirmLabel: 'On the host', confirmIcon: 'peers', altLabel: 'This device', altIcon: 'monitor' });
    if (pick == null) return undefined;
    where = pick === 'confirm' ? s.address : null;
  }
  const fresh = !!s && (!!where || hostOwns(app));
  if (!fresh && app.image && confirmReplace && !(await confirmReplace())) return undefined;
  if (fresh) newEditor(app);
  return { address: where, fresh };
};

// A pasted picture: placed as a new image is, then opened as its own project or laid over the
// open one. False when the user backed out.
export const pasteOver = async (app, file, confirmReplace) => {
  const placed = await placeNewImage(app, { confirmReplace });
  if (!placed) return false;
  if (placed.fresh) openImageHere(app, file, false, placed.address);
  else loadOverCurrent(app, file);
  return true;
};
