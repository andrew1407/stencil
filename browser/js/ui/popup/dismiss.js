// A popup's outside closers: a press outside it, and where asked a page scroll or the window losing focus, call
// `close`. Wired a tick after the open, so the press or right-click that opened it never closes it; `off()`
// takes back whatever was wired, armed or not.

// `inside(target)` keeps a press; `press` names the event ('pointerdown' or 'mousedown', in capture); `scroll`
// closes on any page scroll and `blur` on the window's.
export const dismissOn = ({ close, inside, press = 'pointerdown', scroll = false, blur = false, defer = true }) => {
  const offs = [];
  let live = true;
  const listen = (target, type, fn, capture) => {
    target?.addEventListener?.(type, fn, capture);
    offs.push(() => target?.removeEventListener?.(type, fn, capture));
  };
  const arm = () => {
    if (!live) return;
    listen(globalThis.document, press, (e) => { if (!inside(e.target)) close(e); }, true);
    if (scroll) listen(globalThis.window, 'scroll', close, true);
    if (blur) listen(globalThis.window, 'blur', close);
  };
  if (defer) setTimeout(arm, 0); else arm();
  return () => {
    live = false;
    for (const off of offs.splice(0)) off();
  };
};
