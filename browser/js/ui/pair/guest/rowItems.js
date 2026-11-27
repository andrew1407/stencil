// A saved project row's host entries while this tab is a guest (contract §6a): a local project is
// saved to the host (and stays linked), moved there (the local copy goes) or copied; one of the
// host's gets a local copy of its own. Desktop twin: desktop/src/app/pair/PairTarget.cpp.
import { notify, shortName } from '../../../utils.js';
import { joinedHost } from './target.js';
import { hostReadOnly } from '../../../core/app/viewerLock.js';

export const hostRowItems = ({ app, meta, serverLinked, render, scrollRowIntoView, menuBtn, openElsewhere }) => {
  const host = joinedHost(app);
  if (!host) return [];
  const label = shortName(meta.name || 'Untitled');
  const hostName = host.peerName || 'the host';
  const busy = () => { if (!openElsewhere()) return false; notify('Open in another tab — close it there first', 'fail'); return true; };

  const save = async (move) => {
    if (busy()) return;
    const what = move ? `Move "${label}" to ${hostName}? It leaves this device and lives on the host.`
      : `Save "${label}" to ${hostName}? It stays here too, linked to the host's copy.`;
    if (!(await app.confirm(what, { title: move ? 'Move to host' : 'Save to host', confirmLabel: move ? 'Move' : 'Save', confirmIcon: 'upload', closeAnchor: menuBtn }))) return;
    try {
      await app.projectTransfer.moveProjectToServer(meta.id, host.address);
      if (move) app.projectTransfer.removeProject(meta.id);
      notify(move ? 'Moved to the host' : 'Saved to the host', 'ok');
      render();
      if (!move) scrollRowIntoView(meta.id);
    } catch (err) { notify(`Could not ${move ? 'move' : 'save'} to the host — ${err.message}`, 'fail'); }
  };
  const copy = async () => {
    const name = await app.prompt('Name for the host\'s copy:', { title: 'Copy to host', confirmLabel: 'Copy', confirmIcon: 'copy', defaultValue: `${meta.name || 'Untitled'}-copy`, closeAnchor: menuBtn });
    if (name == null) return;
    try { await app.projectTransfer.copyProjectToServer(meta.id, host.address, { name }); notify('Copied to the host', 'ok'); render(); }
    catch (err) { notify(`Could not copy to the host — ${err.message}`, 'fail'); }
  };
  const localCopy = async () => {
    const name = await app.prompt('Name for the local copy:', { title: 'Make a local copy', confirmLabel: 'Copy', confirmIcon: 'copy', defaultValue: `${meta.name || 'Untitled'}-copy`, closeAnchor: menuBtn });
    if (name == null) return;
    try {
      const newId = await app.projectTransfer.copyServerProjectToLocal({ id: meta.remoteId, serverUrl: meta.address, name: meta.name }, { name });
      notify('Local copy created', 'ok');
      render();
      scrollRowIntoView(newId);
    } catch (err) { notify(`Could not make a local copy — ${err.message}`, 'fail'); }
  };

  if (meta.address === host.address && meta.remoteId != null) return [{ icon: 'download', label: 'Make a local copy', onClick: localCopy }];
  if (serverLinked || hostReadOnly(app)) return [];
  return [
    { icon: 'upload', label: 'Save to host', onClick: () => save(false) },
    { icon: 'peers', label: 'Move to host', onClick: () => save(true) },
    { icon: 'copy', label: 'Copy to host', onClick: copy },
  ];
};
