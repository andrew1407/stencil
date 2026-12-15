#pragma once
// The playstencil skin's ground and glass without a QGraphicsEffect (browser css/playstencil/ground.css,
// js/ui/playstencil/sky.js): one application-wide paint filter. The editor's ground is the moving sky (sky.hpp), painted
// over its own paint and redrawn on the one frame clock while shown and motion runs; the toolbar box and the points panel
// are faint white glass in a thin white rule on their host, under the children; the words wear their text-shadow (words.hpp).
#include "../vsync/GroundBeat.hpp"
#include "../vsync/SkyLayer.hpp"

#include <QObject>
#include <QSet>

class QPaintEvent;
class QWidget;

namespace stencil::support {

  class FocusRings;

  // tiles.css border-radius: 50%: a key the skin draws round, its hover sweep cut round with it.
  bool isPlayStencilRound(const QWidget* w);

  class PlayStencilFrames : public QObject {
   public:
    explicit PlayStencilFrames(QObject* parent);
    ~PlayStencilFrames() override;

    int groundCount() const { return grounds.count(); }
    bool isMoving() const { return grounds.isMoving(); }
    FocusRings* focusRings() const { return rings; }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override;

   private:
    bool paintOver(QWidget* w, QPaintEvent* e);
    bool isBeatDue();
    QRegion waveReach(QWidget* ground) const;

    QSet<QObject*> inside;   // the widgets whose own paint is running under ours
    FocusRings* rings = nullptr;   // the keyboard's outline, a layer a window
    qint64 lastBeat = -1, priorBeat = -1;   // the wave frame the grounds last repainted for, and the one before it
    SkyLayer sky;   // the wave's sky, painted off the GUI thread a beat ahead of its repaint
    GroundBeat grounds;
  };

  // The filter the playstencil look installed, or null while the skin is off (support/playstencil/look.cpp).
  PlayStencilFrames* playStencilFrames();

}  // namespace stencil::support
