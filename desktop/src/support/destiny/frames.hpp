#pragma once
// The destiny skin's ground and panels without a QGraphicsEffect (browser css/destiny/ground.css, windows.css): one
// application-wide paint filter. The editor's ground is painted over its own paint, its smoke drifting on the one
// frame clock while shown and motion runs, only the gaps between the panels repainted; the toolbar box and the points
// panel are filled and ruled on their host under the children, the canvas and a window take their corner ticks.
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVector>

class QPaintEvent;
class QWidget;

namespace stencil::support {

  class FrameTicker;

  class DestinyFrames : public QObject {
   public:
    explicit DestinyFrames(QObject* parent);
    ~DestinyFrames() override;

    // The grounds the drift repaints: tracked as they paint, dropped as they go (a test counts them).
    int groundCount() const { return int(grounds.size()); }
    bool isDrifting() const;

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    struct Ground {
      QPointer<QWidget> w;
      QVector<QPointer<QWidget>> panels;   // the canvas and the points panel: the drift leaves them be
      bool stale = true;
    };
    bool paintOver(QWidget* w, QPaintEvent* e);
    bool paintInset(QWidget* w, QPaintEvent* e);   // a tile's inset ring over its own paint
    void track(QWidget* ground);
    void tick();

    QSet<QObject*> inside;   // widgets whose own paint is running under ours
    QVector<Ground> grounds;
    FrameTicker* ticker = nullptr;
    int step = -1;           // the drift last painted, in whole px of both sheets
  };

  // The filter the destiny look installed, or null while the skin is off (support/destiny/look.cpp).
  DestinyFrames* destinyFrames();

}  // namespace stencil::support
