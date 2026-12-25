// A generic link card as a chat or a feed unfurls a link, in light and dark palettes: the HTML the
// link-preview shots photograph. `tags` are a page's og:/twitter: pairs, `image` the card
// picture's address.
const esc = (s) => String(s ?? '').replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, '&quot;');

const page = (bg, font, css, body) => `<!DOCTYPE html><html><head><meta charset="utf-8"><style>
  body{margin:0;background:${bg};font:${font};padding:16px}a{word-break:break-all;text-decoration:none}
  b,span,small{display:block}img{display:block;width:100%}${css}
</style></head><body><div class="m">${body}</div></body></html>`;

const linkCard = (c) => ({ link, tags, image }) => page(c.page, "15px -apple-system,'Segoe UI',Helvetica,Arial,sans-serif", `
  .m{color:${c.text}}a{color:${c.link}}.q{border-left:4px solid ${c.rule};padding-left:12px;margin-top:6px}
  .t{font-weight:700;color:${c.link}}small{font-weight:700}img{max-width:360px;border-radius:8px;margin-top:8px}`,
  `<a>${esc(link)}</a><div class="q"><small>${esc(tags['og:site_name'])}</small><a class="t">${esc(tags['og:title'])}</a>
  <span>${esc(tags['og:description'])}</span><img src="${esc(image)}" alt=""></div>`);

export const CARD = Object.freeze({
  light: linkCard({ page: '#ffffff', text: '#1d1c1d', link: '#1264a3', rule: '#dddddd' }),
  dark: linkCard({ page: '#1a1d21', text: '#d1d2d3', link: '#1d9bd1', rule: '#565856' }),
});
