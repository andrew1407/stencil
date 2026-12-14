#pragma once
// The cloud around the stage's mark: motes born on its edge, posed by the shared styleFrame and
// blitted through the shared sprite cache. Twin of browser/js/ui/logo/stageCloud.js.
#include <QColor>
#include <QPainter>
#include <QPointF>
#include <QVector>
#include <functional>

#include "dustKit.hpp"
#include "motionPrefs.hpp"

namespace stencil::support {

  using StageRnd = std::function<double()>;

  struct StageMote {
    double x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 0, r = 0, w = 0, len = 0;
    GrainShape shape = GrainShape::DISC;   // set by styleStageMote, with the heading `a`
    double a = 0;
    double spin = 0;   // rad/s the heading turns; the stage's own grains hold theirs
  };

  // A smaller mark (a drag's outline) takes `grainScale` x bigger grains, `rateShare` of the births,
  // `swirlTurns` of a turn on a still mark's headings, up to `spinTurns` turns/s on each grain's own, and
  // `discShape` for a dust disc (a drag's shards fly dust as triangles).
  struct StageCloudTuning {
    double grainScale = 1, rateShare = 1, swirlTurns = 0, spinTurns = 0;
    GrainShape discShape = GrainShape::DISC;
  };

  // A box's edge as a birthplace, `w` × `h` round the centre: thrown out along its normal fanned `spread` turns.
  struct StageRim {
    double w = 0, h = 0, spread = 0;
  };
  // What one step of a box flies: born on `rim` (null: the mark), `births` x the rate, `cap` live (0: the stage's).
  struct StageBirths {
    const StageRim* rim = nullptr;
    double births = 1;
    int cap = 0;
  };

  class LogoStageCloud {
   public:
    LogoStageCloud() = default;
    explicit LogoStageCloud(const StageCloudTuning& tuning) : tuning(tuning) {}
    // A null style flies nothing: the show has no cloud, or motion is off.
    void setStyle(ParticleStyle style, bool on);
    void clear();
    int live() const { return int(motes.size()); }
    const QVector<StageMote>& list() const { return motes; }
    // Where a mote is drawn, from the mark's centre and at its own scale.
    QPointF placed(const StageMote& m, double ms) const;
    // `boost` is the stage's: 1 at rest, more under the pointer, most while it is held.
    void step(double dt, double size, double boost, const QPointF& dir = QPointF(0, 0),
              const StageRnd& rnd = {}, const StageBirths& births = {});
    // `scale` is the mark's own: the grains grow out of the header logo with it and shrink back.
    void draw(QPainter& p, const QPointF& at, double ms, const QColor& accent, const QColor& shade,
              bool dark, double scale = 1.0);

   private:
    QVector<StageMote> motes;
    MoteSprites sprites;
    ParticleStyle style = ParticleStyle::DUST;
    bool on = false;
    StageCloudTuning tuning;
  };

  // The point `u` (0–1) round a w×h box centred on 0, clockwise from its top-left, and its outward normal.
  struct OutlinePoint {
    double x = 0, y = 0, nx = 0, ny = 0;
  };
  OutlinePoint outlinePoint(double w, double h, double u);
  StageMote newStageMote(double size, double reach, const QPointF& dir = QPointF(0, 0),
                         const StageRnd& rnd = {}, const StageRim* rim = nullptr);
  // A styled grain keeps dust's size and, too thin for a line, its body shape; `a` is off its hash.
  StageMote styleStageMote(StageMote m, ParticleStyle style, GrainShape discShape = GrainShape::DISC);
  bool stepStageMote(StageMote& m, double dt);
  double stageMoteAlpha(const StageMote& m);
  int spawnStageCount(double boost, double dt, const StageRnd& rnd = {});
  double drawnStageAlpha(double alpha);

}  // namespace stencil::support
