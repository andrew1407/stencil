// The feelstencil page's light (lib/feelstencil/ground.css): one fixed, clipped layer behind the page holding the floor's
// spotlight and a slow sweep of light, both moved by CSS alone. Browser twin: js/ui/feelstencil/sky.js, the whole file
// (tests/portParity.test.js).
export const SKY_CLASS = 'fl-sky';
let worn = null;   // the one layer in the page, taken out by the next wear or the shed

export const setFeelStencilSky = (doc, on) => {
  worn?.remove?.();
  worn = null;
  const body = doc?.body;
  if (!on || !body?.insertBefore || !doc.createElement) return;
  const sky = doc.createElement('div');
  sky.className = SKY_CLASS;
  sky.setAttribute('aria-hidden', 'true');
  const floor = doc.createElement('div');
  floor.className = 'fl-sky-floor';
  const sweep = doc.createElement('div');
  sweep.className = 'fl-sky-sweep';
  sky.append(floor, sweep);
  body.insertBefore(sky, body.firstChild);
  worn = sky;
};
