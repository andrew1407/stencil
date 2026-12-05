#include "HoverTip.hpp"
#include "CanvasWidget.hpp"
#include "pointerOver.hpp"
#include "../../support/uiTimings.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>

// The coordinate latch's feed: Ctrl/⌘ presses over the canvas, and what lets it go.
// Browser twin: ui/bindings/keys/coordLatch.js.

namespace stencil::gui {

  namespace {
    // App-wide, so a key event is seen once per widget it propagates through: `held` counts one press.
    class LatchWatch : public QObject {
     public:
      // `canvasOf` reads the window's canvas as it stands: it is set after the parts are built.
      LatchWatch(QWidget* window, HoverTip& tip, std::function<CanvasWidget*()> canvasOf)
          : QObject(window), window(window), tip(tip), canvasOf(std::move(canvasOf)) {
        clock.start();
        qApp->installEventFilter(this);
        // A Leave alone missed a pointer gone off the picture, so a pin also checks where it really is (ms).
        offWatch->setInterval(100);
        connect(offWatch, &QTimer::timeout, this, [this] {
          CanvasWidget* canvas = this->canvasOf();
          if (!this->tip.latch.isOn()) offWatch->stop();
          else if (!canvas || !canvas->isVisible() || !pointerOnCanvas(canvas)) letGo();
        });
      }

      bool eventFilter(QObject* watched, QEvent* event) override {
        switch (event->type()) {
          case QEvent::KeyPress: onPress(*static_cast<QKeyEvent*>(event)); break;
          // A key bound to a shortcut (Escape, Cmd+C) comes as this and never as a press.
          case QEvent::ShortcutOverride: {
            const int key = static_cast<QKeyEvent*>(event)->key();
            if (key == Qt::Key_Escape) letGo();
            else if (key != Qt::Key_Control && key != Qt::Key_Meta) tip.latch.chord();
            break;
          }
          case QEvent::KeyRelease: {
            const auto& ke = *static_cast<QKeyEvent*>(event);
            if (!ke.isAutoRepeat() && ke.key() == held) held = 0;
            break;
          }
          case QEvent::MouseButtonPress:
          case QEvent::MouseButtonDblClick:
            // A right press is the canvas menu (CanvasPress.cpp), and macOS's Ctrl+click arrives as one.
            if (static_cast<QMouseEvent*>(event)->button() == Qt::RightButton) letGo();
            else tip.latch.chord();
            break;
          case QEvent::ContextMenu: letGo(); break;
          case QEvent::WindowDeactivate:
            if (watched == window) away();
            break;
          case QEvent::ApplicationStateChange:
            if (static_cast<QApplicationStateChangeEvent*>(event)->applicationState() != Qt::ApplicationActive) away();
            break;
          case QEvent::Leave:
            if (CanvasWidget* canvas = canvasOf(); canvas && watched == canvas && !pointerOnCanvas(canvas)) letGo();
            break;
          default: break;
        }
        return false;
      }

     private:
      void onPress(const QKeyEvent& ke) {
        if (ke.isAutoRepeat()) return;
        const int key = ke.key();
        if (key != Qt::Key_Control && key != Qt::Key_Meta) {
          if (key == Qt::Key_Escape) letGo();
          else tip.latch.chord();
          return;
        }
        if (held == key) return;
        held = key;
        if (tip.latch.press(key, clock.elapsed()) != CoordLatch::Press::ON) return;
        CanvasWidget* canvas = canvasOf();
        if (!(canvas && canvas->hasImage() && pointerOnCanvas(canvas))) { tip.latch.drop(); return; }
        tip.revealPendingNow();
        offWatch->start();
      }

      // Switching away delivers no keyup: a readout up for a held key goes too.
      void away() {
        held = 0;
        offWatch->stop();
        tip.latch.drop();
        tip.hideHoverTooltip();
      }

      void letGo() {
        offWatch->stop();
        if (tip.latch.drop()) tip.hideHoverTooltip();
      }

      QWidget* window;
      HoverTip& tip;
      std::function<CanvasWidget*()> canvasOf;
      QElapsedTimer clock;
      QTimer* offWatch = new QTimer(this);
      int held = 0;   // the latch key down now; 0 = none
    };
  }  // namespace

  bool HoverTip::latchHolds(double imageX, double imageY) {
    const QSize pic = hooks.canvas()->getImage().size();
    if (latch.isOn() && (imageX < 0 || imageY < 0 || imageX > pic.width() || imageY > pic.height())) latch.drop();
    return latch.isOn();
  }

  HoverTip::HoverTip(Hooks hooks)
      : latch(support::uiTimings().doubleTapMs), hooks(std::move(hooks)),
        latchWatch(new LatchWatch(this->hooks.window, *this, this->hooks.canvas)) {}

  // Unhooked here, deleted by the window: a delete mid-teardown sends the window a ChildRemoved its other
  // parts' filters would meet already destroyed.
  HoverTip::~HoverTip() {
    if (qApp) qApp->removeEventFilter(latchWatch);
  }

}  // namespace stencil::gui
