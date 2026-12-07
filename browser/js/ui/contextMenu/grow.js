// The context menu's entry grow (animations/overlay/overlays.css menuPop) against its flyouts: a flyout cannot be placed
// while a panel it hangs off still scales, so a row that slides under a still pointer mid-grow waits for the grow.

// The CSS animations running on `item`'s panel and every panel above it, the menu's own grow among them.
export const panelGrowsOf = (item, menu) => {
  const out = [];
  for (let el = item.closest('.ctx-sub, #ctx-menu') || menu; el; el = el.parentElement?.closest('.ctx-sub, #ctx-menu')) {
    for (const a of el.getAnimations?.() || []) if (!('transitionProperty' in a) && a.playState === 'running') out.push(a);
  }
  return out;
};

// Runs `open` once the grows settle; a later call for the item, or `cancel`, drops the earlier wait.
export const createGrowWait = () => {
  let token = 0;
  return {
    after: (grows, open) => {
      const mine = ++token;
      Promise.all(grows.map((a) => a.finished.catch(() => {}))).then(() => { if (mine === token) open(); });
    },
    cancel: () => { token += 1; },
  };
};
