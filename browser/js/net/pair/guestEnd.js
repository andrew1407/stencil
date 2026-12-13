// What a guest drops once its pairing ends (contract §7): every local project that only stood for
// one of its host's, the editor clearing first when it shows the host's work. Its own projects
// saved to the host and its copies stay, plain local ones. Desktop twin: app/pair/window/PairWindow.cpp.
import { isPairAddress } from '../../core/connection/urlRules.js';
import { newEditor } from '../../core/launch/openFlow.js';
import { notify } from '../../utils/dom.js';

// The host stopped sharing `remoteId`: an editor on it clears, unless it is the guest's own (kept,
// unlinked), and its stand-in goes. False for an address that is not a pairing's.
export const dropHostProject = (app, links, address, remoteId) => {
  if (!isPairAddress(address)) return false;
  const local = links.localOf(address, remoteId);
  const own = links.isOwn(local);
  const shown = app.remoteLink?.address === address && String(app.remoteLink.remoteId) === String(remoteId);
  links.forget(local);
  if (shown) { app.remoteSync?.detach?.(); app.remoteLink = null; }
  if (shown && !own) { newEditor(app); app.updateButtons?.(); }
  if (local != null && !own) app.projectTransfer?.removeProject(local);
  if (shown) notify(own ? 'The host stopped sharing this project — it stays here as your own' : 'The host stopped sharing this project', 'info');
  app.updateProjectTitle?.();
  return true;
};

export const dropStandIns = (app, links) => {
  const gone = links.standIns();
  const onHost = isPairAddress(app.remoteLink?.address);
  const shown = (onHost && !links.isOwn(app.activeProjectId)) || gone.some((id) => String(id) === String(app.activeProjectId));
  if (onHost) { app.remoteSync?.detach?.(); app.remoteLink = null; }
  if (shown) { newEditor(app); app.updateButtons?.(); }
  for (const id of gone) app.projectTransfer?.removeProject(id);
  app.updateProjectTitle?.();
};

// A follow's open that landed after the pairing ended: the project it made stood for the host's, and the
// end has already run, so it goes now (contract §7). Nothing happens unless the editor is on that pairing.
export const dropLateStandIn = (app, address) => {
  if (!isPairAddress(address) || app.remoteLink?.address !== address) return;
  const id = app.activeProjectId;
  app.remoteSync?.detach?.();
  app.remoteLink = null;
  newEditor(app);
  app.updateButtons?.();
  if (id != null) app.projectTransfer?.removeProject(id);
  app.updateProjectTitle?.();
};
