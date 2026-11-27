// The settings page's about footer, under the last card: this extension's version, the DichES
// ecosystem and the source code link with its copy button (config/about.json, a copy of
// common/config/about.json). Twin of the browser app's ui/about/footer.js.
import ABOUT from '../config/about.json' with { type: 'json' };
import { icon } from '../lib/icons.js';

const COPIED_MS = 1500;   // how long the button reads "Copied" before its own title returns
const COPY_TITLE = 'Copy source code link';

const reverts = new WeakMap();

export const copyRepoLink = async (btn, clipboard = globalThis.navigator?.clipboard) => {
  try { await clipboard.writeText(ABOUT.repository); } catch { return false; }
  btn.dataset.title = 'Copied';
  btn.classList?.add('copied');
  clearTimeout(reverts.get(btn));
  reverts.set(btn, setTimeout(() => { btn.dataset.title = COPY_TITLE; btn.classList?.remove('copied'); }, COPIED_MS));
  return true;
};

export const aboutFooter = (doc, version) => {
  const foot = doc.createElement('footer');
  foot.className = 'about';
  // No manifest version (a page opened outside the extension) leaves the left place empty, never a bare "v".
  const ver = Object.assign(doc.createElement('span'), { className: 'about-version', textContent: version ? `v${version}` : '' });
  const eco = Object.assign(doc.createElement('span'), { className: 'about-eco', textContent: ABOUT.ecosystem });
  const repo = Object.assign(doc.createElement('span'), { className: 'about-repo' });
  const link = Object.assign(doc.createElement('a'), {
    className: 'about-link', href: ABOUT.repository, target: '_blank', rel: 'noopener noreferrer', textContent: 'source code',
  });
  const copy = Object.assign(doc.createElement('button'), { type: 'button', className: 'about-copy', innerHTML: icon('link', { size: 12 }) });
  copy.dataset.title = COPY_TITLE;
  copy.setAttribute?.('aria-label', COPY_TITLE);
  copy.addEventListener?.('click', () => copyRepoLink(copy));
  repo.append(link, copy);
  foot.append(ver, eco, repo);
  return foot;
};

export const installAboutFooter = (doc = document, version = globalThis.chrome?.runtime?.getManifest?.().version ?? '') => {
  const foot = aboutFooter(doc, version);
  doc.body.insertBefore(foot, doc.querySelector('body > script') || null);
  return foot;
};
