// Loads the page kit (src/content/pageKit/kit.js) and the named entries onto globalThis, as the
// files half of executeWithKit does in a page; a fresh ?k= evaluates each again.
let loads = 0;
export const loadKit = async (...entries) => {
  const id = ++loads;
  await import(`../../src/content/pageKit/kit.js?k=${id}`);
  for (const e of entries) await import(`../../src/content/pageKit/${e}.js?k=${id}`);
  return globalThis.__stencilPageKit;
};
