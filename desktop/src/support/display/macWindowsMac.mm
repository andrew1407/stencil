// macOS bodies of macWindows.hpp: every top-level's NSWindow tagged sRGB, and a closing dialog's window held on screen
// until its flight shows. macWindows.cpp carries the weak no-ops other platforms and headless binaries link.
#include "macWindows.hpp"

#include <QApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <QWindow>

#import <AppKit/AppKit.h>

namespace stencil::support {

  namespace {
    // Qt tags each backing buffer with its window's colour space.
    void tagSrgb(QWidget* window) {
      NSWindow* ns = nativeWindow(window);
      NSColorSpace* srgb = NSColorSpace.sRGBColorSpace;
      if (ns && srgb && ![ns.colorSpace isEqual:srgb]) ns.colorSpace = srgb;
    }

    class SrgbWindows : public QObject {
     public:
      using QObject::QObject;
      bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() == QEvent::Show && o->isWidgetType() && static_cast<QWidget*>(o)->isWindow())
          tagSrgb(static_cast<QWidget*>(o));
        return false;
      }
    };
  }  // namespace

  NSWindow* nativeWindow(QWidget* w) {
    if (QGuiApplication::platformName() != QLatin1String("cocoa")) return nil;
    QWindow* handle = w && w->isWindow() ? w->windowHandle() : nullptr;
    return handle ? ((__bridge NSView*)reinterpret_cast<void*>(handle->winId())).window : nil;
  }

  void holdOnScreen(QWidget* window, int ms) {
    NSWindow* ns = window && !window->isVisible() ? nativeWindow(window) : nil;
    if (!ns) return;
    [ns orderFront:nil];   // the capture keeps a deleted dialog's NSWindow alive until it is ordered out
    QTimer::singleShot(ms, qApp, [ns, again = QPointer<QWidget>(window)] {
      if (!again || !again->isVisible()) [ns orderOut:nil];   // shown again meanwhile: Qt's, left as it is
    });
  }

  void installSrgbWindows() {
    if (QGuiApplication::platformName() != QLatin1String("cocoa") || qApp->findChild<QObject*>("srgbWindows")) return;
    auto* filter = new SrgbWindows(qApp);
    filter->setObjectName(QStringLiteral("srgbWindows"));
    qApp->installEventFilter(filter);
    for (QWidget* w : QApplication::topLevelWidgets())
      if (w->isVisible()) tagSrgb(w);
  }

}  // namespace stencil::support
