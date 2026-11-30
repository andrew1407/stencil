// The Fullscreen row: whether hovering an edge brings in the strip, the points list and an unpinned chat.
// Desktop twin: dialogs/settings/SettingsDialogMotionRows.cpp buildNotifyRows.
import { fsEdgeReveal, setFsEdgeReveal } from '../../core/settings/fsReveal.js';

// `root`: the Visuals window, which holds the row.
export const wireFsRevealRow = (root) => {
  const box = root.querySelector('#vs-fs-edge-reveal');
  const sync = () => { if (box) box.checked = fsEdgeReveal(); };
  box?.addEventListener('change', () => { setFsEdgeReveal(box.checked); });
  return { populate: sync, isDefault: () => fsEdgeReveal() === true, reset: () => { setFsEdgeReveal(true); sync(); } };
};
