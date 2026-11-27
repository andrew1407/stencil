// The about footer at the end of the Keyboard Shortcuts and Controls Info lists, scrolling with
// them: this app's version, the DichES ecosystem and the source code link with its copy button
// (common/config/about.json). Desktop twin: support/modal/about/footer.cpp; the Chrome
// extension's settings page ends with the same three.
import ABOUT from '../../../../common/config/about.json' with { type: 'json' };
import { APP_VERSION } from '../../config/appVersion.js';
import { notify } from '../../utils.js';
import { icon } from '../icons.js';
import { escapeHtml } from '../escapeHtml.js';
import { copyText } from '../clipboard/text.js';

export const aboutFooterHtml = (version = APP_VERSION) => `
            <div class="app-about">
                <span class="app-about-version">v${escapeHtml(version)}</span>
                <span class="app-about-eco">${escapeHtml(ABOUT.ecosystem)}</span>
                <span class="app-about-repo"><a class="app-about-link" href="${escapeHtml(ABOUT.repository)}" target="_blank" rel="noopener noreferrer">source code</a><button type="button" class="app-about-copy" aria-label="Copy source code link" data-title="Copy source code link">${icon('link', { size: 12 })}</button></span>
            </div>`;

export const copyRepoLink = async (clipboard = globalThis.navigator?.clipboard, say = notify) => {
  const ok = await copyText(ABOUT.repository, { nav: { clipboard } });
  if (ok) say('Source code link copied', 'ok');
  else say('Copy failed — the browser refused the clipboard', 'fail');
  return ok;
};

// One listener on the list that re-renders: a footer rendered again needs no wiring of its own.
export const wireAboutFooter = (root) => {
  const onClick = (e) => { if (e.target?.closest?.('.app-about-copy')) copyRepoLink(); };
  root.addEventListener('click', onClick);
  return () => root.removeEventListener('click', onClick);
};
