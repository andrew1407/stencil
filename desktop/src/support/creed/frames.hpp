#pragma once
// The creed skin's ground and glass without a QGraphicsEffect (browser css/creed/ground.css, js/ui/creed/sky.js): one
// application-wide paint filter. The editor's ground is the moving sky (sky.hpp), painted over its own paint and
// redrawn on the one frame clock while shown and motion runs (at most every other 60 Hz beat: the sea costs a full
// repaint, beside any other motion); the toolbar box and the points panel are dark glass in a thin gold frame on their
// host, under the children.
#include "../vsync/GroundBeat.hpp"
#include "../vsync/SkyLayer.hpp"

#include <QObject>
#include <QSet>

class QPaintEvent;
class QWidget;

namespace stencil::support {

  class CreedFrames : public QObject {
   public:
    explicit CreedFrames(QObject* parent);
    ~CreedFrames() override;

    int groundCount() const { return grounds.count(); }
    bool isMoving() const { return grounds.isMoving(); }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    bool paintOver(QWidget* w, QPaintEvent* e);
    bool paintBevel(QWidget* w, QPaintEvent* e);   // a tile's --cr-bevel over its own paint
    bool paintRing(QWidget* w, QPaintEvent* e);    // a lens's ring, one stroke over its own paint
    bool isBeatDue();
    QSet<QObject*> inside;   // widgets whose own paint is running under ours
    qint64 lastMs = -1;      // the clock at the last repaint
    SkyLayer sky;            // the sea, painted off the GUI thread a beat ahead of its repaint
    GroundBeat grounds;      // the sea's full repaint, at most every MIN_FRAME_MS
  };

  // The filter the creed look installed, or null while the skin is off (support/creed/look.cpp).
  CreedFrames* creedFrames();

}  // namespace stencil::support
