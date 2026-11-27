// The toolbar's pairing button: offered to its window's shell as an opener (click, double-click for the mini
// popup, right-click, Alt-hover). A ghost until a pairing is live, then filled, its tooltip naming this device's
// side. Desktop twin: app/actions/ActionsBuilder.cpp.
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { composeControlTitle } from '../../utils/keys.js';
import { hotkeys } from '../../core/settings/hotkeys.js';
import { offerOpener } from '../modal/registry.js';
import { STATUS_MARK } from '../tip/content.js';

const ROLE_LINE = Object.freeze({ host: 'Set up as a host', guest: 'Connected as a client' });
// A guest's line says what the host lets it do (contract §6b).
const ACCESS_WORD = Object.freeze({ edit: 'editor', view: 'viewer' });

const wear = (btn, base, on, role) => {
  if (!btn) return;
  btn.classList.toggle('active', on);
  btn.dataset.title = role ? `${base}\n${STATUS_MARK}${role}` : base;
  btn.dataset.tip = composeControlTitle(btn, hotkeys.isMac, (id) => hotkeys.get(id));
};

export const wirePairButtons = (root) => {
  const rtc = root.querySelector('#pair-rtc-btn');
  const base = rtc?.dataset.title || '';
  offerOpener('pair-modal-overlay', rtc);
  return subscribe(EVENTS.pairChanged, (e) => {
    const s = e.detail || {};
    const host = s.status === 'hosting';
    const live = host || s.status === 'joined';
    const role = !live ? '' : host ? ROLE_LINE.host : `${ROLE_LINE.guest} · ${ACCESS_WORD[s.access] || ACCESS_WORD.edit}`;
    wear(rtc, base, live, role);
  });
};
