#pragma once
// A drag's painted overlays, private to support/drag: the ghost of the control under the pointer and the
// control it left, each a mouse-transparent child of the window, so QApplication::widgetAt sees through them;
// the look they share with a drop target's glow (dropGlow.hpp). Browser twins: ui/canvas/dragGhost.js, css icon/drag.css.
#include "markGlow.hpp"
#include "targetCorner.hpp"

#include <QColor>
#include <QPixmap>
#include <QPointer>
#include <QWidget>
#include <memory>

class QPainter;

namespace stencil::support {

  class FrameTicker;
  class ShardLayer;

  // What a drag's overlays wear, read off the motion mode as each is made: a ring (None, Sliding, Transition),
  // dust (Particles, Water, Fire) or neon light.
  enum class DragLook { OUTLINE, MOTES, NEON };
  DragLook dragLook();
  // Whether those looks move: motion on, and on the offscreen platform only where a suite lets dust fly.
  bool dragLookMoves();
  // css `box-shadow: 0 0 0 <width> <ring>, 0 0 <blur> <haze>` round `box`.
  void paintShadow(QPainter& p, const QRectF& box, double radius, QColor colour, double width, double ring,
                   double blur, double haze);
  QColor dragAccent(const QWidget* w);   // the chosen accent: webcore re-points Highlight at its navy
  // The neon frame's tube a px outside `box`, its corners `corner` px; `beat` 0..1 the rim's breath.
  void paintNeonTube(QPainter& p, const QRectF& box, const QColor& accent, double beat, double corner);

  // The ghost's rim at `ms` into the drag, 0..1: a slow breath, held full when motion is reduced.
  double ghostShine(double ms, bool still);

  class DragGhost : public QWidget {
   public:
    // `grab`: where the pointer took hold, in source; a null `picture` takes the source's own grab. Any other
    // picture is a mark shining along its shape, but a `row`: a list row's opaque face, worn whole under the rim.
    DragGhost(QWidget* source, const QPoint& grab, const QPixmap& picture = QPixmap(), bool row = false);
    void follow(const QPoint& global);
    // The control's picture alone, without the room its shining rim takes.
    QSize faceSize() const;
    int cornerRadius() const { return corner; }   // px: a row's as its skin rounds it, else the rim's own
    ~DragGhost() override;
    DragLook getLook() const { return look; }
    bool isAnimated() const { return ticker != nullptr; }
    int dustLive() const;   // the shards its cloud carries now
    bool isLit() const { return !lit.glyph.isNull(); }   // a control's glyph burning in its hot core

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    void tick();

    QPixmap face;
    QPixmap glowNear, glowFar;   // a mark's shadows along its own shape; null for a control
    LitGhost lit;                // a control's face lit while lifted (lightGhost); its glyph null for a mark or a row
    DragLook look = DragLook::OUTLINE;
    int pad = 0;   // px the widget stands off the face on every side: the rim's shine
    QPoint grab;
    bool row = false;
    int corner = 0;
    QColor accent;
    FrameTicker* ticker = nullptr;   // null while the look is still
    QPointer<ShardLayer> dust;   // the window-wide layer its shards fly on, under it
    qint64 born = 0, lastBeat = 0;   // FramePulse::now() ms
    QPointF velocity, lastAt;        // px/s, smoothed; where the last beat saw it, in its window
  };

  // The control a drag left, waiting for a cancelling return: seen through, dashed round its edge.
  class DragSourceMark : public QWidget {
   public:
    // `held` (GLOBAL) is what the press took: a whole control, or one cell of a table.
    DragSourceMark(QWidget* source, const QRect& held);

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    QPointer<QWidget> source;
    QColor veil;
    QColor dash;
    double radius = 0;   // px: the control's own corner, a cell's the glow's
  };

}  // namespace stencil::support
