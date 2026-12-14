#include "dragDust.hpp"

#include "logoStageRules.hpp"   // the stage's birth rate
#include "skinPrefs.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../vsync/FramePulse.hpp"

#include <QRandomGenerator>
#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    // browser rimMotes.js SHARDS: SIZE_PX the stage size a box flies at (its short side, clamped), so throw, drift and
    // tail scale to it; births per px of rim (the stage's rate round its ~600 px edge) and ~2 live per px, clamped.
    constexpr double SIZE_PX[2] = {28, 60}, REACH = 1, PAD_PX = 2;
    constexpr double BIRTHS_PER_PX = 1.0 / 600, CAP_PER_PX = 2, CAP_PX[2] = {80, 3000};
    constexpr double SPREAD_TURNS = 0.08, GRAIN_SCALE = 3;   // lifts the small stage's grain to fine dots
    constexpr double OVER_REACH = 1.3, OVER_BIRTHS = 1.5, OVER_CAP = 1.5;
    constexpr int SETTLE_SEED = 7;
    constexpr double SETTLE_STEP_MS = 16.7;
    constexpr int SPRITE_REACH_PX = 12;   // past a shard's centre its sprite and its style's drift may draw
  }  // namespace

  ShardBudget shardBudget(const QSizeF& body, bool over) {
    const double w = body.width() + 2 * PAD_PX, h = body.height() + 2 * PAD_PX, perim = 2 * (w + h);
    ShardBudget b;
    b.size = std::clamp(std::min(body.width(), body.height()), SIZE_PX[0], SIZE_PX[1]);
    b.reach = REACH * (over ? OVER_REACH : 1);
    b.births = perim * BIRTHS_PER_PX * (over ? OVER_BIRTHS : 1);
    b.cap = static_cast<int>(std::lround(std::clamp(perim * CAP_PER_PX, CAP_PX[0], CAP_PX[1]) * (over ? OVER_CAP : 1)));
    b.rim = StageRim{w, h, SPREAD_TURNS};
    return b;
  }

  OutlineShards::OutlineShards(ParticleStyle style)
      : cloud(StageCloudTuning{GRAIN_SCALE}) {   // the stage's round grain, no spin
    cloud.setStyle(style, true);
  }

  void OutlineShards::step(double dt, const QSizeF& body, bool over, const QPointF& pull, const StageRnd& rnd) {
    const ShardBudget b = shardBudget(body, over);
    const bool ghost = !pull.isNull();   // a ghost sheds the logo's full rate and count: its tail is the stage's plume
    const double births = ghost ? std::max(1.0, b.births) : b.births;
    const int cap = ghost ? std::max(logoStageConfig().cloudMaxLive, b.cap) : b.cap;
    cloud.step(dt, b.size, b.reach, pull, rnd, StageBirths{&b.rim, births, cap});
  }

  void OutlineShards::settle(double ms, const QSizeF& body, bool over) {
    QRandomGenerator seeded(SETTLE_SEED);
    const StageRnd rnd = [&seeded] { return seeded.generateDouble(); };
    cloud.clear();
    for (double t = 0; t < ms; t += SETTLE_STEP_MS) step(SETTLE_STEP_MS, body, over, QPointF(), rnd);
  }

  QColor skinDragInk(bool shard) { return skinLook().token(shard ? "--drag-shard" : "--drag-accent", skinDark()); }

  void OutlineShards::draw(QPainter& p, const QPointF& centre, double ms) {
    p.setRenderHint(QPainter::Antialiasing, false);
    // The skin's drag pair (browser rimMotes.js SHARD_PAIR), each falling back to the dust's.
    const QColor accent = skinDragInk(false), shard = skinDragInk(true);
    cloud.draw(p, centre, ms, accent.isValid() ? accent : particleAccent(), shard.isValid() ? shard : particleShade(),
               isParticleDark());
  }

  ShardLayer::ShardLayer(QWidget* window, ParticleStyle style) : QWidget(window), shards(style) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setGeometry(window->rect());
    show();
  }

  void ShardLayer::beat(double dt, const QPointF& centre, const QSizeF& body, const QPointF& pull, bool over) {
    shards.step(dt, body, over, pull);
    place(centre);
  }

  void ShardLayer::settle(double ms, const QPointF& centre, const QSizeF& body, bool over) {
    shards.settle(ms, body, over);
    place(centre);
  }

  void ShardLayer::place(const QPointF& centre) {
    this->centre = centre;
    repaintReach();
  }

  void ShardLayer::repaintReach() {
    if (size() != parentWidget()->size()) setGeometry(parentWidget()->rect());
    QRectF reach(centre, QSizeF());
    const double ms = static_cast<double>(FramePulse::now());
    for (const StageMote& m : shards.list()) reach |= QRectF(centre + shards.placed(m, ms), QSizeF(1, 1));
    const QRect now = reach.toAlignedRect().adjusted(-SPRITE_REACH_PX, -SPRITE_REACH_PX, SPRITE_REACH_PX, SPRITE_REACH_PX);
    update(QRegion(dirty) | QRegion(now));
    dirty = now;
  }

  void ShardLayer::paintEvent(QPaintEvent*) {
    QPainter p(this);
    shards.draw(p, centre, static_cast<double>(FramePulse::now()));
  }

}  // namespace stencil::support
