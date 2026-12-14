#pragma once
// A drop target's glow while a drag is live, a mouse-transparent child of the window: a clear ring, the logo stage's
// shards thrown out of its outline or a neon tube, as the motion mode is (dragLook), over a skin's own ring.
// Browser twin: ui/drag/iconDrag.js markDropTarget and css/animations/icon/drag.css.
#include "dragOverlays.hpp"

#include <QPainter>
#include <QPointer>
#include <QWidget>
#include <memory>

namespace stencil::support {

  class ShardLayer;

  class DropGlow : public QWidget {
   public:
    explicit DropGlow(QWidget* target);
    ~DropGlow() override;
    void setOver(bool over);
    void track();   // re-fits the glow around wherever the target is now
    DragLook getLook() const { return look; }
    // Its look moves on the frame clock: shards, or a neon rim's pulse.
    bool isAnimated() const;
    void beat();   // one frame: flies the shards and repaints the band round the target the look lives in
    int shardsLive() const;
    QRect bodyRect() const;   // the target's lit body in the glow's own coordinates, clipped as its viewport clips it

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    QRectF bodyBox() const;
    QRectF ringBox() const;
    void settleShards();
    QPointF centre() const;   // the body's centre in the window
    void paintSkinRing(QPainter& p, const QRectF& box, double radius) const;

    QPointer<QWidget> target;
    bool over = false;
    QRect body;            // bodyRect()
    bool clipped = false;  // the target runs out of a scrolled viewport: its own drawn shape is not traced
    QPointer<ShardLayer> shards;   // window-wide, deleted with the glow; null but in a particle mode
    qint64 lastBeat = 0;   // FramePulse::now() ms
    TargetShape shape;   // the target's drawn body, which every ring and glow grows from as css box-shadow does
    DragLook look = DragLook::OUTLINE;
  };

  // The live glows' shared frame clock: on the pulse while any glow moves, off it once none does.
  bool dropGlowsBeating();

}  // namespace stencil::support
