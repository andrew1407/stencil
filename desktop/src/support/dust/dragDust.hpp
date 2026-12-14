#pragma once
// The grains a drag sheds under Particles, Water and Fire: the logo stage's cloud (logoStageCloud) scaled to the box
// as the stage scales it to its mark, fine round dots born along a box's outline, dense at the rim and thinning with distance — round a lit drop
// target, and round the ghost, bursting while it is held still and trailing it as the logo's plume as it moves.
// Browser twin: browser/js/ui/drag/look/rimMotes.js.
#include "logoStageCloud.hpp"

#include <QSizeF>
#include <QWidget>

namespace stencil::support {

  // What a box `body` px flies a step: the stage size (its short side, clamped), reach, births (x the rate), live cap.
  struct ShardBudget {
    double size = 0, reach = 0, births = 0;
    int cap = 0;
    StageRim rim;
  };
  ShardBudget shardBudget(const QSizeF& body, bool over);
  // The skin's --drag-accent, or its --drag-shard; invalid where it sets none (the dust's colours stand).
  QColor skinDragInk(bool shard);

  class OutlineShards {
   public:
    explicit OutlineShards(ParticleStyle style);
    // `pull` the box's heading (headingOfState): (0,0) bursts all round, a heading streams a trail behind it.
    void step(double dt, const QSizeF& body, bool over, const QPointF& pull = QPointF(), const StageRnd& rnd = {});
    // A frozen cloud: `ms` of flight on a fixed seed, for a look held still (the canvas's frame).
    void settle(double ms, const QSizeF& body, bool over);
    void draw(QPainter& p, const QPointF& centre, double ms);
    int live() const { return cloud.live(); }
    const QVector<StageMote>& list() const { return cloud.list(); }
    QPointF placed(const StageMote& m, double ms) const { return cloud.placed(m, ms); }

   private:
    LogoStageCloud cloud;
  };

  // A window-wide, mouse-transparent layer one box's shards fly on (the ghost's, a lit target's), so they are not cut off
  // at the box's own widget, as on the browser's one drag overlay; each beat repaints only where they were and are.
  class ShardLayer : public QWidget {
   public:
    ShardLayer(QWidget* window, ParticleStyle style);
    // `centre` in the window, `body` the box's size, `pull` its heading, `over` a hovered box's; `dt` ms.
    void beat(double dt, const QPointF& centre, const QSizeF& body, const QPointF& pull, bool over = true);
    void settle(double ms, const QPointF& centre, const QSizeF& body, bool over);   // a still cloud, shown full
    void place(const QPointF& centre);   // the box moved: its cloud rides along
    QPointF at() const { return centre; }
    int live() const { return shards.live(); }

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    void repaintReach();   // the region its shards fly in, last frame's and this one's
    OutlineShards shards;
    QPointF centre;
    QRect dirty;   // where the last paint drew
  };

}  // namespace stencil::support
