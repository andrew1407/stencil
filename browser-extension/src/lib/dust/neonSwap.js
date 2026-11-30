// Neon's palette swap: the page and every open window light up as a Neon window opens — beams from the control that
// made the change, the traced frame and the laser seam left to right, of lib/motion/genie/neon.js (loaded as a module
// once, ahead of any swap). Browser motion/genie/neonSwap.js. Classic script — see accent.js; after swapGenie.js, which asks it.
(function () {
  const K = window.StencilKit;
  // Browser genie/neonSwap.js NEON_SWAP_MS (a Neon window's opening), held to it by tests/lib/dust/neonSwap.test.js.
  const NEON_SWAP_MS = 728;
  const LAYER = 'swap-neon-light', STEPS = 24, PAGE_INSET_PX = 4;
  let neon = null;
  let current = null;   // the stop of the light on screen; a newer swap ends it
  try { import('../motion/genie/neon.js').then(function (m) { neon = m; }, function () {}); } catch (e) { /* no module loader */ }

  // The edge a box lights from: the left of a wide one, the top of one taller than wide (browser neonSwapSide).
  const neonSide = function (w, h) { return w < h ? 'up' : 'left'; };
  // A box lit from `side` as far as the seam, on a linear clock (browser neonSwapKeyframes); '' before the painter loads.
  const neonKeyframes = function (name, side) {
    if (!neon) return '';
    const frames = [];
    for (let k = 0; k <= STEPS; k++) {
      const t = k / STEPS, dark = Math.round((1 - neon.neonLit(t)) * 10000) / 100;
      const inset = side === 'up' ? 'inset(0 0 ' + dark + '% 0)' : 'inset(0 ' + dark + '% 0 0)';
      frames.push(Math.round(t * 1000) / 10 + '% { clip-path: ' + inset + '; }');
    }
    return '@keyframes ' + name + ' { ' + frames.join(' ') + ' }';
  };
  // Under Neon, the page's reveal onto <html> (lib/animations/themeSwap.css); false otherwise, or before the painter loads.
  let sheet = null;
  const writeNeonShape = function (root, px) {
    const on = K.readMotion() === 'neon' && !!px && !!neon && typeof document.createElement === 'function' && !!document.head;
    if (root.classList && root.classList.toggle) root.classList.toggle('theme-swap-neon', on);
    if (!on) return false;
    if (!sheet || !sheet.isConnected) { sheet = document.createElement('style'); document.head.appendChild(sheet); }
    sheet.textContent = neonKeyframes('themeSwapNeon', neonSide(px.w, px.h));
    root.style.setProperty('--swap-ms', NEON_SWAP_MS + 'ms');
    return true;
  };
  // Mounted inside the transition's update, its own layer over the page and the windows; `play` from `ready`. `origin`
  // is the control's centre (px; the left edge's middle without one).
  const mountNeonSwap = function (boxes, origin) {
    try {
      if (!neon || !document.body || typeof requestAnimationFrame !== 'function') return null;
      if (current) current();
      const w = window.innerWidth, h = window.innerHeight, dpr = Math.min(window.devicePixelRatio || 1, 2);
      const stage = document.createElement('canvas'), ctx = stage.getContext && stage.getContext('2d');
      if (!ctx) return null;
      stage.className = 'swap-neon'; stage.style.viewTransitionName = LAYER;
      stage.width = Math.round(w * dpr); stage.height = Math.round(h * dpr);
      stage.style.width = w + 'px'; stage.style.height = h + 'px';
      ctx.scale(dpr, dpr);
      document.body.appendChild(stage);
      const look = neon.neonLook(document);
      const list = [{ left: PAGE_INSET_PX, top: PAGE_INSET_PX, width: w - 2 * PAGE_INSET_PX, height: h - 2 * PAGE_INSET_PX }]
        .concat((boxes || []).map(function (r) { return { left: r.left, top: r.top, width: r.width, height: r.height }; }))
        .filter(function (r) { return r.width > 8 && r.height > 8; });
      let raf = 0, reveal = null;
      const stop = function () { cancelAnimationFrame(raf); stage.remove(); if (current === stop) current = null; };
      current = stop;
      const play = function (ms) {
        const t0 = performance.now();
        const frame = function (now) {
          // The page's reveal as it plays sets the clock, so the seam rides the clip's edge to the frame.
          if (!reveal && document.getAnimations) reveal = document.getAnimations().find(function (a) { return a.animationName === 'themeSwapNeon'; }) || null;
          const shown = reveal && reveal.effect ? reveal.effect.getComputedTiming().progress : null;
          const t = Number.isFinite(shown) ? shown : (now - t0) / Math.max(1, ms);
          ctx.clearRect(0, 0, w, h);
          if (t >= 1) { stop(); return; }
          list.forEach(function (win) {
            const at = origin || { x: 0, y: h / 2 }, icon = { left: at.x - 1, top: at.y - 1, width: 2, height: 2 };
            neon.paintNeon(ctx, null, win, icon, neonSide(win.width, win.height), 1 - t, look);
          });
          raf = requestAnimationFrame(frame);
        };
        raf = requestAnimationFrame(frame);
      };
      return { play: play, stop: stop };
    } catch (e) { return null; }   // a stub environment: the palette is already written
  };
  K.NEON_SWAP_MS = NEON_SWAP_MS; K.neonSide = neonSide; K.neonKeyframes = neonKeyframes; K.writeNeonShape = writeNeonShape; K.mountNeonSwap = mountNeonSwap;
})();
