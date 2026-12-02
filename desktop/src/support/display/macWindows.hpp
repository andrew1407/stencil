#pragma once
// What Qt leaves to the native window on macOS (macWindowsMac.mm); elsewhere no-ops. Every window's pixels are sRGB,
// as a browser page's are, and a closing dialog stays on screen until its flight shows.
class QWidget;
#ifdef __OBJC__
@class NSWindow;
#endif

namespace stencil::support {

  // Each top-level tagged sRGB, for the compositor to convert: untagged, a wide-gamut screen showed the numbers raw,
  // #ffff00 as P3's yellow and the retrowave violet pinker than the browser's (user report).
  void installSrgbWindows();
  // A just-hidden `window` ordered back in for `ms` as it last looked, then out: the flight that replaces it maps a
  // frame or two later, and the gap blinked the dialog away and back before its close (user report).
  void holdOnScreen(QWidget* window, int ms);
#ifdef __OBJC__
  // The NSWindow under a top-level widget, or nil off cocoa or before it has one.
  NSWindow* nativeWindow(QWidget* w);
#endif

}  // namespace stencil::support
