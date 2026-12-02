// macOS body of attachHaloBelow (popoverHalo.hpp): the halo becomes an AppKit child window ordered below the
// dialog, so it moves with it, stays under it, and neither takes a click nor leaves when the app is switched away.
#include "popoverHalo.hpp"
#include "../../../support/display/macWindows.hpp"

#include <QGuiApplication>
#include <QWidget>

#import <AppKit/AppKit.h>

namespace stencil::gui {

  void attachHaloBelow(QWidget* dlg, QWidget* halo) {
    if (QGuiApplication::platformName() == QLatin1String("offscreen")) return;
    NSWindow* dw = support::nativeWindow(dlg);
    NSWindow* hw = support::nativeWindow(halo);
    if (!dw || !hw) return;
    hw.animationBehavior = NSWindowAnimationBehaviorNone;
    hw.hidesOnDeactivate = NO;
    hw.ignoresMouseEvents = YES;
    hw.collectionBehavior = NSWindowCollectionBehaviorManaged | NSWindowCollectionBehaviorFullScreenAuxiliary;
    if (hw.parentWindow != dw) {
      [hw.parentWindow removeChildWindow:hw];
      [dw addChildWindow:hw ordered:NSWindowBelow];
    }
  }

}  // namespace stencil::gui
