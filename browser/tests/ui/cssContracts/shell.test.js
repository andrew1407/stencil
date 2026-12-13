// CSS contracts (tests/helpers/cssContract.js): the declarations a re-pin of tests/pins/css.json may never drop, as rows
// over the same file-blind inventory, one test per area. The shell: the notification stack and the motion preference.
import { cssContractTests } from '../../helpers/cssContract.js';

cssContractTests({
  'notifications: the host is a click-through column, each toast its own balloon': [
    { why: 'the host is the column, not a toast, and the empty column never eats clicks', sel: '#notify-balloon',
      has: { 'flex-direction': 'column', 'pointer-events': 'none' } },
    { why: 'the balloon look moved to .notify-toast', sel: '#notify-balloon', lacks: ['background'] },
    { why: 'per-message toasts carry it; the entrance fills BACKWARDS only — forwards would pin transform:none and kill the '
      + 'clickable toast\'s hover lift', sel: '.notify-toast', has: { animation: /^notifyEnter [^;]*backwards$/ } },
    { why: 'only a clickable toast opts back into pointer events', sel: '.notify-toast.notify-clickable',
      has: { 'pointer-events': 'auto' } },
    { why: 'and the exit is its own', sel: '.notify-toast.notify-leaving', has: { animation: /^notifyLeave\b/ } },
  ],
  'motion preference: None stills everything, Slide keeps only the chat entry': [
    { why: 'data-motion="none" collapses every animation', match: /^\|(?:.*, )?:root\[data-motion="none"\] \*(?:,|$)/,
      has: { 'animation-duration': '0.01ms !important' } },
    { why: '\'slide\' needs no rules of its own except the chat entry, whose only entrance ever WAS its dust',
      sel: '.chat-slide-in', has: { animation: /^chatRiseIn\b/ } },
  ],
});
