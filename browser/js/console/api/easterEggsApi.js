// ── window.stencil.EasterEggs — the logo shows, one call each ─────────────────
// The same entry the header mark's hold and a typed word take, so a call runs the show the
// accent would not: the table is config/logoStage.json.
import { cliModeOn, cliModeGate } from '../shell/gate.js';
import { CLI_MODE } from '../shell/table.js';

const CLI_WORDS = Object.freeze([CLI_MODE.typedWord, 'cli']);

export const createEasterEggsApi = ({ app, guard, ui = {} }) => {
  let stencil;
  const showNames = ui.SHOW_NAMES ?? [];
  const shows = {};
  const run = (name) => { cliModeGate('a logo show'); return ui.activateShow(name, app, ui.markOrigin(), { replace: true }); };
  for (const name of showNames) {
    shows[name] = () => { run(name); return stencil; };
  }
  shows.close = () => { ui.closeLogoStage(); return stencil; };
  // The words themselves, and one call to run any of them: the same list a keyboard spells out,
  // the CLI mode's word among them.
  shows.what = () => [...showNames, ...CLI_WORDS];
  shows.of = (word) => {
    const w = String(word ?? '').trim().toLowerCase();
    if (CLI_WORDS.includes(w)) { ui.enterCliMode(app); return stencil; }
    const name = showNames.find((n) => n.toLowerCase() === w);
    if (name) run(name);
    return stencil;
  };
  // The terminal over the page (ui/cli/mode.js); while it is on, the facade's UI members refuse.
  Object.defineProperty(shows, 'cliMode', {
    enumerable: true,
    get: () => cliModeOn(),
    set: (on) => { if (!!on === cliModeOn()) return; if (on) ui.enterCliMode(app); else ui.exitCliMode(app); },
  });
  // Every show as a switch (`neonOnMode = true`); webcoreMode only dresses the page, never opens one.
  for (const name of showNames) {
    Object.defineProperty(shows, `${name}Mode`, {
      enumerable: true,
      get: () => ui.showActive(name, app),
      set: (on) => { if (on) cliModeGate('a logo show'); ui.setShow(name, app, on); },
    });
  }

  return {
    api: { get EasterEggs() { return guard(shows); } },
    setFacade: (f) => { stencil = f; },
  };
};
