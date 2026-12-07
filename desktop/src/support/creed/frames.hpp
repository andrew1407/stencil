#pragma once
// The creed skin's ground and glass without a QGraphicsEffect (browser css/creed/ground.css, js/ui/creed/sky.js): one
// application-wide paint filter. The editor's ground is the moving sky (sky.hpp), painted over its own paint and
// redrawn on the one frame clock while shown and motion runs (at most every other 60 Hz beat: the sea costs a full
// repaint); the toolbar box and the points panel are dark glass in a thin gold frame on their host, under the children.
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVector>

class QPaintEvent;
class QWidget;

namespace stencil::support {

  class FrameTicker;

  class CreedFrames : public QObject {
   public:
    explicit CreedFrames(QObject* parent);
    ~CreedFrames() override;

    int groundCount() const { return int(grounds.size()); }
    bool isMoving() const;

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    bool paintOver(QWidget* w, QPaintEvent* e);
    bool paintBevel(QWidget* w, QPaintEvent* e);   // a tile's --cr-bevel over its own paint
    bool paintRing(QWidget* w, QPaintEvent* e);    // a lens's ring, one stroke over its own paint
    void track(QWidget* ground);
    void tick();

    QSet<QObject*> inside;   // widgets whose own paint is running under ours
    QVector<QPointer<QWidget>> grounds;
    FrameTicker* ticker = nullptr;
    qint64 lastMs = -1;      // the clock at the last repaint
  };

  // The filter the creed look installed, or null while the skin is off (support/creed/look.cpp).
  CreedFrames* creedFrames();

}  // namespace stencil::support
