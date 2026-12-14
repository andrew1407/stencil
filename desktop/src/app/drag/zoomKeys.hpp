#pragma once
// The zoom keys pressed as the − / + buttons are: a tap is one click step (×2 with Shift), a hold zooms
// on from the keydown until its key or a modifier comes up or the window loses focus; the OS's
// auto-repeat adds nothing. The registry's zoomIn/zoomOut(Big) and the fixed Alt+= / Alt+− (numpad + / −).
// Browser twin: browser/js/ui/bindings/keys/zoomKeys.js.
#include "zoomPress.hpp"

#include <QKeySequence>
#include <QPointer>

class QKeyEvent;
class QWidget;

namespace stencil::gui {

  class ZoomKeys : public QObject {
   public:
    struct Hooks {
      std::function<QWidget*()> window;                     // the editor window the keys belong to
      std::function<bool()> enabled;                        // an image to zoom
      std::function<bool()> bigYields;                      // Alt+Shift+↑/↓ is the selection's flip now
      std::function<QKeySequence(const QString& id)> bound;  // a hotkey id's sequence as the user bound it
    };
    // Watches the application's keys; `clock` reads ms, none = a monotonic clock.
    ZoomKeys(QObject* parent, ZoomView view, Hooks hooks, std::function<qint64()> clock = {});
    ~ZoomKeys() override;

    // One click step toward `sign`: the View menu's Zoom In / Zoom Out.
    void tap(int sign, bool big = false) { zoom->tap(sign, pressKind(big)); }
    ZoomPress* press() const { return zoom; }

   protected:
    bool eventFilter(QObject* obj, QEvent* ev) override;

   private:
    struct Match {
      int sign = 0;
      bool big = false;
    };
    Match match(const QKeyEvent* e) const;
    bool ours(QObject* obj) const;
    void end();

    Hooks hooks;
    ZoomPress* zoom;
    int heldKey = 0;
  };

}  // namespace stencil::gui
