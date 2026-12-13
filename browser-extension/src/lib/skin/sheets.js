// A session skin's stylesheets, linked on its first wear instead of by every page: a classic script whose tag stands
// where a page's skin sheets go (after its own, before lib/skin/'s shared ones) and carries data-skin-sheets. It links the
// stored skin's render-blocking before first paint; window.StencilSkinSheets links any other before the stamp
// (lib/prefs/shellPrefs.js) and fetches its painters (`prepare`, lib/skin/install.js). Browser twin: js/ui/skin/load.js.
(function () {
  const anchor = document.currentScript;
  if (!anchor || !anchor.hasAttribute('data-skin-sheets')) return;
  // Each skin's sheets, lib/<skin>/<name>.css in cascade order.
  const SHEETS = Object.freeze({
    webcore: 'tokens chrome windows', aqua: 'tokens chrome windows', retrowave: 'tokens chrome windows',
    vice: 'tokens chrome windows chat', destiny: 'tokens chrome windows chat', creed: 'tokens ground chrome windows chat',
    playstencil: 'tokens ground chrome windows chat', feelstencil: 'tokens ground chrome windows chat',
  });
  const worn = {};    // name → the promise of its sheets and painters
  const ready = {};   // name → true once that promise has settled
  const at = function (path) { return new URL('../' + path, anchor.src).href; };
  const linkSheets = function (name, block) {
    return Promise.all(SHEETS[name].split(' ').map(function (sheet) {
      const link = document.createElement('link');
      link.rel = 'stylesheet';
      link.href = at(name + '/' + sheet + '.css');
      if (block) link.setAttribute('blocking', 'render');
      const done = new Promise(function (settle) { link.onload = link.onerror = function () { settle(); }; });
      anchor.before(link);
      return done;
    }));
  };
  const facade = {
    sheets: SHEETS,
    prepare: null,   // name → a promise of its painters, set by the page's module half
    ready: function (name) { return ready[name] === true; },
    // Resolves once the skin's sheets and painters are in; a skin is fetched once however often it is worn.
    wear: function (name, block) {
      if (!Object.hasOwn(SHEETS, name)) return Promise.resolve();
      if (!worn[name]) {
        const painters = facade.prepare ? Promise.resolve(facade.prepare(name)).catch(function () {}) : null;
        worn[name] = Promise.all([linkSheets(name, block), painters]).then(function () { ready[name] = true; });
      }
      return worn[name];
    },
  };
  window.StencilSkinSheets = facade;
  const stored = document.documentElement.getAttribute('data-skin');
  if (Object.hasOwn(SHEETS, stored)) {
    const preload = document.createElement('link');
    preload.rel = 'modulepreload';
    preload.href = at(stored + '/skin.js');
    anchor.before(preload);
    facade.wear(stored, true);
  }
})();
