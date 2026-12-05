// The quick-crop modal's stylesheet (content/pageKit/modal.js mounts it): the shell's look and its
// sand-grain entrance, which re-themes through the host's --st-* variables. Classic script.
pageKitModalStyle: {
  const K = globalThis.__stencilPageKit;
  if (!K) break pageKitModalStyle;
  // The #app-tooltip mask from lib/theme/tooltip.css: three coprime dot screens dying at
  // different rates; at 120% they overlap, so a settled panel is solid. `d` is 0…1.
  const grain = (d) => {
    const stop = (rate) => `radial-gradient(circle at 50% 50%,#000 ${Math.max(0, 120 - rate * d)}%,`
      + `transparent ${Math.max(0, 128 - rate * d)}%)`;
    return `${stop(160)},${stop(140)},${stop(125)}`;
  };
  // Chrome doesn't interpolate gradients in mask-image (hence discrete steps) and resolves
  // mask-size against the FIRST layer, so the three sizes ride in every keyframe.
  const SIZES = '4px 4px,7px 7px,11px 11px';
  const grainFrames = (name, levels, ends) => `@keyframes ${name}{` + levels.map((d, i) => {
    const pct = Math.round((i / (levels.length - 1)) * 100);
    const edge = i === 0 ? ends[0] : (i === levels.length - 1 ? ends[1] : '');
    return `${pct}%{${edge}-webkit-mask-image:${grain(d)};mask-image:${grain(d)};`
      + `-webkit-mask-size:${SIZES};mask-size:${SIZES};}`;
  }).join('') + '}';
  const FORM = [1, 0.82, 0.64, 0.48, 0.32, 0.16, 0];
  // The template's text is the stylesheet byte for byte, so it keeps its own indentation.
  K.modalCss = () => `
    /* Isolation: everything is scoped inside the shadow root, and the few INHERITED
       properties that would otherwise cross the boundary (font, colour, spacing,
       direction) are reset here — the host page must not be able to restyle the shell. */
    :host{all:initial;}
    *{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;
      letter-spacing:normal;text-transform:none;direction:ltr;}
    /* Entrance/exit: the panel FORMS OUT OF SAND and disperses again — the same grain the
       extension's own surfaces use (lib/animations/reveal.css). It is the MASK form of the
       effect, not the cloned-mote form the menus play: this panel frames a live <iframe>,
       and a mote layer would mean cloning that iframe a hundred-odd times. Disabled under
       reduced-motion (block at the bottom). */
    @keyframes stencilBackdropIn{from{opacity:0}to{opacity:1}}
    @keyframes stencilBackdropOut{from{opacity:1}to{opacity:0}}
    ${grainFrames('stencilPanelIn', FORM,
      ['opacity:0;transform:translate(-50%,-46%) scale(.96);',
       'opacity:1;transform:translate(-50%,-50%) scale(1);'])}
    ${grainFrames('stencilPanelOut', [...FORM].reverse(),
      ['opacity:1;transform:translate(-50%,-50%) scale(1);',
       'opacity:0;transform:translate(-50%,-52%) scale(.97);'])}
    .backdrop{position:fixed;inset:0;background:rgba(0,0,0,.55);
      animation:stencilBackdropIn .2s ease both;}
    .wrap.leaving .backdrop{animation:stencilBackdropOut .26s ease both;}
    /* Colours come from the host's CSS variables (set from the user's Appearance +
       accent choice), so the shell matches the framed page and re-themes live. */
    .panel{position:fixed;left:50%;top:50%;transform:translate(-50%,-50%);
      width:min(1040px,94vw);height:min(760px,90vh);display:flex;flex-direction:column;
      background:var(--st-bg);border:1px solid var(--st-line);border-radius:12px;overflow:hidden;
      box-shadow:0 20px 60px rgba(0,0,0,.45);
      -webkit-mask-size:4px 4px,7px 7px,11px 11px;
      mask-size:4px 4px,7px 7px,11px 11px;
      -webkit-mask-position:0 0,2px 3px,5px 1px;
      mask-position:0 0,2px 3px,5px 1px;
      -webkit-mask-composite:source-over;mask-composite:add;
      animation:stencilPanelIn .34s cubic-bezier(.16,1,.3,1) both;}
    .wrap.leaving .panel{animation:stencilPanelOut .26s cubic-bezier(.4,0,1,1) both;}
    .bar{display:flex;align-items:center;gap:8px;padding:8px 12px;background:var(--st-panel);
      border-bottom:1px solid var(--st-line);color:var(--st-text);font:600 13px system-ui,sans-serif;}
    .bar .sp{flex:1}
    /* Ghost buttons matching the extension's .icon-btn: panel-2 fill, hairline border,
       accent on hover — legible on either palette. */
    .bar button{background:var(--st-panel2);border:1px solid var(--st-line);color:var(--st-text);
      border-radius:6px;width:30px;height:28px;cursor:pointer;font-size:14px;line-height:1;
      display:inline-flex;align-items:center;justify-content:center;
      transition:background .15s ease,border-color .15s ease,color .15s ease,transform .12s ease;}
    .bar button:hover{background:var(--st-accent);border-color:var(--st-accent);color:#fff;transform:translateY(-1px);}
    .bar button:focus-visible{outline:2px solid var(--st-accent);outline-offset:2px;}
    .bar button:active{transform:translateY(1px) scale(.96);}
    .bar button svg{display:block;--ic-on:0;overflow:visible;}
    /* Per-icon hover motion for the two glyphs this shell carries, on the canonical
       values (common/config/iconMotion.json, ported in lib/animations/iconHover.css — this
       surface is injected and can't link it): the arrow LEAVES the box, and the cross
       is struck out one stroke at a time, because close/clear/disconnect all mean
       "make this go away". Transform / stroke-dashoffset only, so the bar can't reflow. */
    @keyframes stencilDrawSlash{from{stroke-dashoffset:17}to{stroke-dashoffset:0}}
    .bar button svg,.bar button svg *{transition:transform .2s cubic-bezier(.16,1,.3,1);}
    .bar button svg *{transform-box:view-box;}
    .bar button.tab:hover svg{--ic-on:1;}
    .bar button.tab svg .ic-arrow{transform:translate(calc(var(--ic-on)*1.4px),calc(var(--ic-on)*-1.4px));}
    .bar button.close svg .ic-stroke{stroke-dasharray:17;}
    .bar button.close:hover svg .ic-stroke{animation:stencilDrawSlash .27s cubic-bezier(.33,1,.68,1) both;}
    .bar button.close:hover svg .ic-stroke:nth-of-type(2){animation-delay:.27s;}
    @media (prefers-reduced-motion: reduce){
      .backdrop,.panel{animation-duration:.001ms;}
      /* A half-formed panel is a surprise, not motion — show it whole. */
      .panel{-webkit-mask-image:none !important;mask-image:none !important;}
      .bar button{transition-duration:.001ms;}
      /* The glyph stays in its rest pose — which is also each motion's end state. */
      .bar button svg,.bar button svg *{--ic-on:0 !important;animation:none !important;transition:none !important;}
    }
    .loading{position:absolute;left:0;right:0;bottom:0;top:45px;display:flex;
      align-items:center;justify-content:center;color:var(--st-muted);font:13px system-ui,sans-serif;}
    iframe{flex:1;width:100%;border:0;background:var(--st-bg);position:relative;}
  `;
}
