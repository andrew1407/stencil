// A pictured reply in the transcript: what the turn was about (llm-chat.md §14.3), the pictures
// under the bubble's text, the entries its menu gains (§14.2), and a notice per action; a clip's
// actions take its frame on screen (§14.6).
import { AUTO_DISMISS_MS } from '../../../lib/chat/ui.js';
import { droppedPicturesText, pictureDestinations, pictureMenuEntries } from '../../../llm/replyPictures.js';
import { appendPictures, pictureAt } from './view.js';

const fromEntry = (e) => ({ name: e.name || '', serverUrl: e.shared ? e.serverUrl || '' : '' });

// The first image the user attached, else the first the plan attached from the listing.
export const turnOrigin = (attachments = [], result = null, listing = []) => {
  for (const a of attachments) {
    const entry = Number.isInteger(a && a.index) ? listing[a.index] : null;
    if (entry) return fromEntry(entry);
    if (a && a.name) return { name: a.name, serverUrl: '' };
  }
  for (let r = result; r; r = r.continuation) {
    for (const c of r.cards || []) {
      const i = c.kind === 'attach' ? (c.attached || []).find((n) => listing[n]) : undefined;
      if (i !== undefined) return fromEntry(listing[i]);
    }
  }
  return { name: '', serverUrl: '' };
};

// `actions` from createPictureActions; `getConnections` is the panel's live server list.
export const createPictureBubbles = ({ view, actions, getConnections = () => [], append = appendPictures }) => {
  const players = new Map();   // clip picture → its mounted player, until dispose
  // The picture an action takes: a clip's frame on screen as a PNG, a picture itself.
  const stillOf = async (p) => {
    if (!p.clip) return p;
    const player = players.get(p);
    if (!player) throw new Error('the clip is no longer playing');
    return player.still();
  };

  // `verb` names the done notice ('Saved'; '' tells only a failure), `attempt` the failed one ('save').
  const report = async (verb, attempt, run) => {
    try {
      const done = await run();
      if (verb) view.addCard('download', `${verb} “${done.name}” ${done.where}`, true);
    } catch (err) {
      view.addCard('x', `Could not ${attempt} the picture: ${err?.message || err}`, false, AUTO_DISMISS_MS);
    }
  };

  // Each round's origin is the turn's; its pictures ride the bubble's menu meta, never the history.
  const show = (bubble, result) => {
    const pictures = result.pictures || [];
    if (pictures.length) {
      const origin = result.origin || { name: '' };
      append(bubble, pictures, {
        onOpen: (p) => report('Opened', 'open', async () => actions.openReplace(await stillOf(p), origin)),
        onSave: (p) => report('Saved', 'save', async () => actions.saveCopy(await stillOf(p), origin)),
        onClip: (p, player) => players.set(p, player),
      });
      view.msgMeta.set(bubble, { ...(view.msgMeta.get(bubble) || {}), pictures, origin });
    }
    const lost = droppedPicturesText(result.dropped);
    if (lost) view.addWarn(lost);
  };

  // The entries above a pictured bubble's own; none for any other bubble.
  const menuLead = (target) => {
    if (!target.pictures || !target.pictures.length) return [];
    const picture = pictureAt(target.pictures, target.clicked);
    const save = (destination, open) => () => report(open ? 'Saved and opened' : 'Saved', 'save',
      async () => actions.saveTo(await stillOf(picture), target.origin, destination, { open }));
    const download = (what) => () => report('', 'download', async () => actions.download(
      what === 'clip' ? picture : await stillOf(picture), target.origin));
    return pictureMenuEntries(pictureDestinations(getConnections()), { clip: !!picture.clip }).map((e) => {
      if (e.download) return { label: e.label, icon: e.icon, run: download(e.download) };
      return e.children
        ? { label: e.label, icon: e.icon, children: e.children.map((d) => ({
          label: d.label, icon: d.kind === 'server' ? 'server' : 'monitor', run: save(d, e.open) })) }
        : { label: e.label, icon: e.icon, run: save(e.destination, e.open) };
    });
  };

  // Every clip stops and gives back its media; the transcript is being cleared.
  const dispose = () => {
    for (const player of players.values()) player.dispose();
    players.clear();
  };

  return { show, menuLead, dispose };
};
