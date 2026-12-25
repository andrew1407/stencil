// The link-preview pair under usecases/docs/browser/img: a link that opens the cat, unfurled from the
// og: tags the served index.html carries, as cards.mjs lays a chat's link card out, light and dark.
// The published root maps onto the app server's, so the card picture is this checkout's.
import { pairNames } from '../../lib/theme/selector.mjs';
import { CARD } from './cards.mjs';

const PUBLISHED = 'https://andrew1407.github.io/stencil/';

// Every og:/twitter: pair of the page a crawler fetches at `url`.
async function cardTags(url) {
  const html = await (await fetch(url, { headers: { 'User-Agent': 'Mozilla/5.0 (compatible; link-preview)' } })).text();
  const tags = {};
  for (const m of html.matchAll(/<meta\s+(?:property|name)="((?:og|twitter):[^"]+)"\s+content="([^"]*)"/g)) tags[m[1]] = m[2];
  if (!tags['og:image']) throw new Error(`${url} carries no og:image`);
  return tags;
}

export function makeLinkPreviewSteps({ config, runner, browser, appUrl }) {
  const link = `${PUBLISHED}?source=${config.url('siamese')}`;
  return Object.freeze(pairNames('link-preview').map((name) => ({ name, run: async (ctx, theme) => {
    const tags = await cardTags(appUrl);
    const image = tags['og:image'].replace(PUBLISHED, appUrl);
    const page = await browser.newPage({ viewport: config.get('viewports.linkPreview'), deviceScaleFactor: config.get('dpr') });
    await page.setContent(CARD[theme]({ link, tags, image }));
    await page.waitForFunction(() => [...document.images].every((img) => img.complete && img.naturalWidth > 0));
    await runner.shot(page, name, { fullPage: true });
    await page.close();
  } })));
}
