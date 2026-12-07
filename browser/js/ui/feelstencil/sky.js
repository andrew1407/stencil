// The feelstencil page's light (css/feelstencil/ground.css): one fixed, clipped layer behind the app holding the floor's
// spotlight and a slow sweep of light, both moved by CSS alone, so nothing that moves can widen the page.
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
