// The quick-crop / editor modal (lib/drop/overlay.js mountStencilModal runs it). If the frame never
// posts 'ready' (CSP/mixed content), the modal drops and a tab opens instead. The palette arrives
// as data (lib/prefs/shellTheme.js) with 'system' already resolved — never prefers-color-scheme,
// which a host page answers. Loaded after kit.js and modalStyle.js; classic script.
pageKitModal: {
  const K = globalThis.__stencilPageKit;
  if (!K) break pageKitModal;
  const ID = 'stencil-ext-modal';
  const FALLBACK = {
    dark: { bg: '#21242d', panel: '#2b2f3a', panel2: '#343948', line: '#3d4354', text: '#e8eaf0', muted: '#9aa0b0' },
    light: { bg: '#f4f5f7', panel: '#ffffff', panel2: '#eceef3', line: '#d4d8e2', text: '#1d2230', muted: '#6b7180' },
  };
  // No native `title` here either; lib/tip/controlTooltip.js never runs over the host page, so
  // the two icons' data-title shows no tooltip.
  const MARKUP =
    '<div class="backdrop"></div>' +
    '<div class="panel">' +
      '<div class="bar"><span class="title"></span><span class="sp"></span>' +
        '<button class="tab" data-title="Open in a full tab instead"><svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M18 13v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h6"/><g class="ic-arrow"><polyline points="15 3 21 3 21 9"/><line x1="10" y1="14" x2="21" y2="3"/></g></svg></button>' +
        '<button class="close" data-title="Close (Esc)"><svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><line class="ic-stroke" x1="18" y1="6" x2="6" y2="18"/><line class="ic-stroke" x1="6" y1="6" x2="18" y2="18"/></svg></button></div>' +
      '<div class="loading">Loading…</div>' +
      '<iframe allow="clipboard-read; clipboard-write"></iframe>' +
    '</div>';

  // Mirror of lib/prefs/shellTheme.js injectedScheme + resolveShellMode; the page's own media
  // query is the last resort.
  const themer = (host, t) => {
    const prefersDark = () => { try { return !!(window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches); } catch (e) { return false; } };
    const resolveMode = (mode) => {
      if (mode === 'dark' || mode === 'light') return mode;
      if (t.resolved === 'dark' || t.resolved === 'light') return t.resolved;
      return prefersDark() ? 'dark' : 'light';
    };
    return (mode, accent) => {
      const resolved = resolveMode(mode);
      const p = ((t.palettes || FALLBACK)[resolved]) || FALLBACK[resolved];
      // Readable from outside the shadow root.
      host.setAttribute('data-stencil-theme', resolved);
      for (const k in p) host.style.setProperty('--st-' + k, p[k]);
      host.style.setProperty('--st-accent', accent || '#7c3aed');
      host.style.colorScheme = resolved;   // native scrollbars/controls inside the shell
    };
  };

  // lib/accent/accent.js mirrors the mode + accent KEY into storage, and the worker pushes each
  // change (MSG.STORE_CHANGED, background/handlers/pageStore.js), so an open modal re-themes live.
  const themeFollower = (t, applyTheme) => (m) => {
    if (!m || m.type !== 'stencil-store-changed' || m.area !== 'local' || !m.changes) return;
    const changes = m.changes;
    if (!changes.stencil_theme && !changes.stencil_theme_resolved && !changes.stencil_accent) return;
    const mode = changes.stencil_theme ? changes.stencil_theme.newValue : t.mode;
    if (changes.stencil_theme_resolved) t.resolved = changes.stencil_theme_resolved.newValue;
    const key = changes.stencil_accent ? changes.stencil_accent.newValue : '';
    const accent = (key && (t.accents || {})[key]) || t.accent;
    t.mode = mode;
    t.accent = accent;
    applyTheme(mode, accent);
  };

  // Listeners go at once, the node on a timer; idempotent across every close route.
  const LEAVE_MS = 260;
  const wire = ({ host, root, wrap, frame, url, handoff, readyTimeoutMs, onStore }) => {
    const openTab = () => {
      // Literal MSG.OPEN_TAB (lib/messages.js) — page code cannot import; keep in sync.
      try { chrome.runtime.sendMessage({ type: 'stencil-open-tab', url }); }
      catch { window.open(url, '_blank'); }
    };
    try { chrome.runtime.onMessage.addListener(onStore); } catch (e) { /* no extension messaging here */ }
    // A page that removes the node itself sends no teardown; its removal unhooks the same way.
    const gone = typeof MutationObserver === 'function' ? new MutationObserver(() => { if (!host.isConnected) cleanup(); }) : null;
    const cleanup = () => {
      document.removeEventListener('keydown', onKey, true);
      window.removeEventListener('message', onMsg);
      try { chrome.runtime.onMessage.removeListener(onStore); } catch (e) { /* noop */ }
      clearTimeout(timer); if (gone) gone.disconnect();
    };
    let leaving = false;
    const close = () => {
      if (leaving) return;
      leaving = true;
      cleanup();
      wrap.classList.add('leaving');
      host.style.pointerEvents = 'none';
      setTimeout(() => host.remove(), LEAVE_MS);
    };
    const onKey = (e) => { if (e.key === 'Escape') close(); };
    const onMsg = (e) => {
      const d = e.data;
      if (e.source !== frame.contentWindow || !d || d.source !== 'stencil-modal') return;   // only OUR frame may post
      if (d.type === 'ready') {
        clearTimeout(timer);
        const editorOrigin = handoff && new URL(url).origin;   // a frame that says ready loaded a valid url
        if (handoff && e.origin !== editorOrigin) return void (close(), openTab());   // redirected: a tab keeps the payload
        if (handoff) frame.contentWindow.postMessage({ source: 'stencil-extension', type: 'handoff', hash: handoff }, editorOrigin);
        root.querySelector('.loading')?.remove();
      } else if (d.type === 'close') {
        close();
      }
    };
    const timer = setTimeout(() => { close(); openTab(); }, readyTimeoutMs || 3000);
    window.addEventListener('message', onMsg);
    document.addEventListener('keydown', onKey, true);
    host.addEventListener('stencil-teardown', cleanup);
    wrap.querySelector('.close').onclick = close;
    wrap.querySelector('.backdrop').onclick = close;
    wrap.querySelector('.tab').onclick = () => { close(); openTab(); };
    return gone;
  };

  K.mountModal = (url, title, readyTimeoutMs, theme) => {
    // A replaced modal unhooks its page listeners and its fallback timer before its node goes.
    const existing = document.getElementById(ID);
    if (existing) { existing.dispatchEvent(new Event('stencil-teardown')); existing.remove(); }
    const host = document.createElement('div');
    host.id = ID;
    host.style.cssText = 'all:initial;position:fixed;inset:0;z-index:2147483647;';
    const root = host.attachShadow ? host.attachShadow({ mode: 'closed' }) : host;
    // A host page reads every frame src back (Resource Timing): the editor waits on `#stencil-await`.
    const cut = url.indexOf('#stencil='), handoff = cut < 0 ? '' : url.slice(cut);
    const t = theme || {};
    const applyTheme = themer(host, t);
    applyTheme(t.mode, t.accent);
    const style = document.createElement('style');
    style.textContent = K.modalCss();
    const wrap = document.createElement('div');
    wrap.className = 'wrap';   // .wrap.leaving is what plays the dispersal
    wrap.innerHTML = MARKUP;
    root.append(style, wrap);
    wrap.querySelector('.title').textContent = title || 'Stencil';
    const frame = wrap.querySelector('iframe');
    const gone = wire({ host, root, wrap, frame, url, handoff, readyTimeoutMs, onStore: themeFollower(t, applyTheme) });
    frame.src = handoff ? url.slice(0, cut) + '#stencil-await' : url;
    (document.body || document.documentElement).appendChild(host);
    if (gone) gone.observe(host.parentNode, { childList: true });
  };
}
