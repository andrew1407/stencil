import { notify, shortName } from '../../../utils.js';
import { rowLeave } from './rowMotion.js';
import { rowLeaveDust, ITEM_DUST_MS } from '../../motion/surface/tiles.js';
import { deleteRemoteProject as removeRemoteProject } from '../../../net/remoteSync.js';
import { clearedToast } from '../../../core/project/transferController.js';
import { isPairAddress } from '../../../core/connection/urlRules.js';

// A paired host's project is copied: only the host moves or deletes it.
const toLocal = (app, meta) => (isPairAddress(meta.serverUrl)
  ? app.projectTransfer.copyServerProjectToLocal(meta) : app.projectTransfer.moveProjectToLocal(meta));

// "Move to local" in the words of what toLocal does to `rows`: a server's project leaves the server, a host's stays
// with its host. `ask` is the confirm's arguments, `told` the done and failed toasts.
const toLocalWords = (rows) => {
  const hosted = rows.filter((s) => isPairAddress(s.meta?.serverUrl)).length;
  const moved = rows.length - hosted;
  const copies = hosted > 0 && !moved;
  const question = !hosted ? `Move ${moved} server project(s) to local? They will be removed from the server.`
    : !moved ? `Copy ${hosted} project(s) of the paired host to local? They stay with the host.`
      : `Move ${moved} server project(s) to local and copy ${hosted} of the paired host? Only the server's are removed from it.`;
  return {
    ask: [question, { title: copies ? 'Copy to local' : 'Move to local', confirmLabel: copies ? 'Copy' : 'Move', confirmIcon: copies ? 'copy' : 'download' }],
    told: [copies ? 'Copied to local' : hosted ? 'Moved or copied to local' : 'Moved to local', copies ? 'Could not copy' : 'Could not move'],
  };
};

// The batch-select toolbar's actions, each through runBatch, which names partial failures —
// a failed row comes back on the settle render and would otherwise look silently dropped.
export function wireBatchActions(deps) {
  const {
    app, batchBtns, sel, selected, selectables, doomed, clearSelection, allSelected,
    updateBatchBar, render, pickServer, beginRemoval, rowById, invalidateRemotes,
  } = deps;
  const deleteRemoteProject = (serverUrl, id) => removeRemoteProject(app.connections, serverUrl, id);

  // `rows` overrides the checked set for a caller that has already let it go: the removal clears
  // the selection as the rows start leaving, so what to act on is captured before that.
  // `okText` words a clean run of `done` (a removal says it as the rest of the window does).
  const runBatch = async (fn, okMsg, failMsg, settle = null, rows = null,
    okText = (done) => `${okMsg} (${done})`) => {
    let done = 0;
    const failures = [];
    for (const s of (rows || sel())) {
      try { await fn(s); done++; }
      catch (err) { failures.push({ name: shortName(s.meta?.name || 'Untitled'), message: err.message }); }
    }
    clearSelection();
    // `settle` is the hold the CALLER opened before the rows started leaving (it knows
    // when that was); batches with no removal just re-render.
    if (settle) await settle(); else render();
    if (!failures.length) { if (done) notify(okText(done), 'ok'); return; }
    const names = failures.slice(0, 3).map((f) => `"${f.name}"`).join(', ')
      + (failures.length > 3 ? ` +${failures.length - 3} more` : '');
    notify(done
      ? `${okMsg} ${done} of ${done + failures.length} — failed on ${names}: ${failures[0].message}`
      : `${failMsg} ${names} — ${failures[0].message}`, 'fail');
  };
  batchBtns.clear.addEventListener('click', () => { clearSelection(); render(); });
  // Select-all toggles over the CURRENT render's rows (the filtered view), so a
  // filtered "select all" never sweeps up projects the user cannot see.
  document.getElementById('projects-select-all')?.addEventListener('click', () => {
    if (allSelected()) selected.clear();
    else for (const [k, e] of selectables) selected.set(k, e);
    updateBatchBar();
    render();
  });
  batchBtns.remove.addEventListener('click', async () => {
    if (!selected.size) return;
    if (!(await app.confirm(`Remove ${selected.size} selected project(s)? Server projects are deleted from the server.`, { title: 'Remove projects', danger: true, confirmIcon: 'trash' }))) return;
    // Every selected row scatters at once, then the batch runs. Budgeted: rowLeaveDust coarsens
    // each row's grain on a mass removal so the TOTAL mote count stays bounded.
    const settle = beginRemoval();
    const keys = [...selected.keys()];
    for (const k of keys) doomed.add(k);
    const rows = sel();
    const leaving = Promise.all(rows.map((s, i) =>
      rowLeave(rowById(s.id), rowLeaveDust(rows.length, i, ITEM_DUST_MS))));
    // The bar answers NOW, beside the rows' own dust, rather than after it (connections modal
    // parity — the rows are already `doomed`, so nothing is left to select).
    selected.clear();
    updateBatchBar();
    await leaving;
    await runBatch(async (s) => {
      if (s.kind === 'remote') {
        await deleteRemoteProject(s.serverUrl, s.id);
        invalidateRemotes();
      } else { app.projectTransfer.removeProject(s.id); }
    }, 'Removed', 'Could not remove', settle, rows, clearedToast);
    // …released only now: runBatch's settle render has rebuilt the pool without them.
    for (const k of keys) doomed.delete(k);
    updateBatchBar();
  });
  batchBtns.moveServer.addEventListener('click', async () => {
    const address = await pickServer('Move the selected projects to which server?');
    if (!address) return;
    await runBatch(s => app.projectTransfer.moveProjectToServer(s.id, address), 'Moved to server', 'Could not move');
  });
  batchBtns.copyServer.addEventListener('click', async () => {
    const address = await pickServer('Copy the selected projects to which server?');
    if (!address) return;
    await runBatch(s => app.projectTransfer.copyProjectToServer(s.id, address), 'Copied to server', 'Could not copy');
  });
  batchBtns.moveLocal.addEventListener('click', async () => {
    if (!selected.size) return;
    if (!(await app.confirm(...toLocalWords(sel()).ask))) return;
    await runBatch(s => toLocal(app, s.meta), ...toLocalWords(sel()).told);
  });
  batchBtns.copyLocal.addEventListener('click', async () => {
    await runBatch(s => app.projectTransfer.copyServerProjectToLocal(s.meta), 'Copied to local', 'Could not copy');
  });
}
