// The Image section's "Make a copy" button: a list of the three scopes, each opening the copy
// confirmation (ui/modal/copyProjectModal.js) grown out of its row. A click toggles the list at
// once; right-click, long press and Alt+hover open it as every modal icon's popover does.
import { icon } from '../icons.js';
import { COPY_SCOPES, COPY_SCOPE_LABELS, COPY_SCOPE_ICONS } from '../../core/project/copy/options.js';
import { wireTriggerMenu } from '../popup/triggerMenu.js';

const scopeRow = (what, pick) => {
  const li = document.createElement('li');
  li.className = 'accent-dd-opt';
  li.setAttribute('role', 'option');
  li.dataset.copyScope = what;
  li.innerHTML = `<span class="ctx-icon">${icon(COPY_SCOPE_ICONS[what])}</span><span class="ctx-label">${COPY_SCOPE_LABELS[what]}</span>`;
  li.addEventListener('click', () => pick(what, li.getBoundingClientRect()));
  return li;
};

let home = null;
// The toolbar's copy button, where a copy started from the canvas menu flies home (null unwired).
export const copyProjectButton = () => home;

export function wireCopyProjectMenu(trigger, app) {
  if (!trigger) return;
  home = trigger;
  const pick = (what, at) => {
    close();
    document.querySelector('stencil-copy-project-modal')?.openFor({ id: null, what }, { from: at, backTo: trigger });
  };
  const { menu, close } = wireTriggerMenu(trigger, {
    canOpen: () => !!app.image,
    openFull: ({ menu: list, openPopover, close: shut }) => (list.hidden ? openPopover() : shut()),
    eagerClick: true,
  });
  for (const what of COPY_SCOPES) menu.appendChild(scopeRow(what, pick));
}
