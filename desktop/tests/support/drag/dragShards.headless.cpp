// The shards a drag throws under a particle mode (support/dust/dragDust over logo/logoStageCloud): born on a box's
// outline and flown out of it, triangles in Dust, denser under the pointer, capped, a plume behind a moving box; and
// every kind of lit target (button, field, header section, a cell its viewport clips, the canvas) wears the look.
#include "iconDragParts.hpp"
#include "dragDust.hpp"
#include "dragOverlays.hpp"
#include "dropGlow.hpp"
#include "dropSpots.hpp"
#include "motionPrefs.hpp"
#include "vsync/FramePulse.hpp"

#include <QHeaderView>
#include <QImage>
#include <QLineEdit>
#include <QRandomGenerator>
#include <QTableWidget>
#include <QTest>

namespace {
  // How far `at` lies outside the box `half` round the origin: < 0 inside it.
  double outside(const QPointF& at, const QSizeF& half) {
    const double dx = std::abs(at.x()) - half.width(), dy = std::abs(at.y()) - half.height();
    return dx > 0 && dy > 0 ? std::hypot(dx, dy) : std::max(dx, dy);
  }

  // Lit pixels a glow paints outside its target's body.
  int litOutside(DropGlow* g) {
    QImage img(g->size(), QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    g->render(&img);
    int lit = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) lit += !g->bodyRect().adjusted(-2, -2, 2, 2).contains(x, y) && qAlpha(img.pixel(x, y)) > 60;
    return lit;
  }

  DropGlow* glowOf(QWidget& window) {
    for (QObject* o : window.children())
      if (auto* g = dynamic_cast<DropGlow*>(o)) return g;
    return nullptr;
  }

  void flightCases() {
    QRandomGenerator seeded(3);
    const StageRnd rnd = [&seeded] { return seeded.generateDouble(); };
    const QSizeF box(40, 30), half(20, 15);
    OutlineShards cloud(ParticleStyle::DUST);
    cloud.step(16.7, box, false, QPointF(), rnd);
    bool born = cloud.live() > 0, outward = true, shards = true;
    for (const StageMote& m : cloud.list()) {
      born = born && outside(QPointF(m.x, m.y), half) > -0.5;
      outward = outward && outside(QPointF(m.x + m.vx * 0.05, m.y + m.vy * 0.05), half) > outside(QPointF(m.x, m.y), half);
      shards = shards && m.shape == GrainShape::DISC && m.spin == 0 && m.r >= 0.2 && m.r <= 2;
    }
    check(born, "shards are born on the target's outline");
    check(outward, "…and fly out of it");
    check(shards, "Dust sheds the logo's round grains as fine dots, 0.2–2 px, unspun");
    for (int i = 0; i < 40; ++i) cloud.step(16.7, box, false, QPointF(), rnd);
    double reach = 0;
    for (const StageMote& m : cloud.list()) reach = std::max(reach, outside(cloud.placed(m, 0), half));
    check(cloud.live() > 150 && reach > 3 && reach < box.height() / 2, "a dense cloud hugging the rim, scaled to the box");

    OutlineShards rest(ParticleStyle::DUST), over(ParticleStyle::DUST);
    for (int i = 0; i < 60; ++i) {
      rest.step(16.7, box, false, QPointF(), rnd);
      over.step(16.7, box, true, QPointF(), rnd);
    }
    check(over.live() > rest.live() * 6 / 5, "under the pointer a target throws more");
    check(over.live() <= shardBudget(box, true).cap && rest.live() <= shardBudget(box, false).cap,
          "a target never carries past its cap");
    check(shardBudget(QSizeF(800, 600), false).cap == 3000 && shardBudget(QSizeF(20, 20), false).cap == 192 &&
              shardBudget(QSizeF(4, 4), false).cap == 80,
          "…2 a px of rim, 80–3000, as the browser's");
    check(std::abs(shardBudget(QSizeF(146, 146), false).births - 1) < 1e-9 && shardBudget(box, false).size == 30 &&
              shardBudget(QSizeF(800, 600), false).size == 60 && shardBudget(QSizeF(20, 20), false).size == 28,
          "a stage-sized rim sheds the stage's rate; a box flies at its short side, 28–60");

    OutlineShards ghost(ParticleStyle::WATER);
    for (int i = 0; i < 20; ++i) ghost.step(16.7, box, true, QPointF(1, 0), rnd);
    int behind = 0;
    for (const StageMote& m : ghost.list()) behind += m.vx < 0;
    check(ghost.live() > 0 && behind == ghost.live(), "a box moving right throws its plume back to the left");
    OutlineShards plume(ParticleStyle::DUST), still(ParticleStyle::DUST);
    for (int i = 0; i < 30; ++i) {
      plume.step(16.7, box, false, QPointF(1, 0), rnd);
      still.step(16.7, box, false, QPointF(), rnd);
    }
    check(plume.live() > still.live() * 3, "a moving ghost sheds the logo's full rate: a dense plume");

  }
}  // namespace

int main(int argc, char** argv) {
  qunsetenv("STENCIL_NO_ANIM");
  QApplication app(argc, argv);
  dustOnOffscreen() = true;
  flightCases();

  QWidget window;
  window.resize(1000, 800);
  window.show();
  auto* button = new QPushButton(QStringLiteral("+"), &window);
  button->setGeometry(40, 40, 28, 28);
  auto* field = new QLineEdit(QStringLiteral("12"), &window);
  field->setGeometry(120, 40, 60, 24);
  auto* table = new QTableWidget(4, 3, &window);
  table->setGeometry(40, 120, 260, 90);
  QHeaderView* head = table->horizontalHeader();
  auto* cell = new QWidget();
  table->setCellWidget(1, 1, cell);
  auto* canvas = new QWidget(&window);
  canvas->setGeometry(360, 120, 600, 600);
  for (QWidget* w : window.findChildren<QWidget*>()) w->show();
  QApplication::processEvents();
  // Row 1 runs out of the viewport's bottom halfway down.
  table->resize(table->width(), table->height() - table->viewport()->height() + table->rowHeight(0) + table->rowHeight(1) / 2);
  QApplication::processEvents();
  QWidget* section = dropZone(head, QRect(head->sectionViewportPosition(1), 0, head->sectionSize(1), head->height()));
  const int baseline = FramePulse::instance().size();

  struct Kind { QWidget* w; const char* name; };
  for (const MotionMode mode : {MotionMode::PARTICLES, MotionMode::FIRE, MotionMode::NEON, MotionMode::SLIDE}) {
    setMotionMode(mode);
    std::printf("-- mode %d\n", int(mode));
    for (const Kind k : {Kind{button, "button"}, Kind{field, "field"}, Kind{section, "header section"},
                         Kind{cell, "clipped cell"}, Kind{canvas, "canvas"}}) {
      for (const bool over : {false, true}) {
        markDropTarget(k.w, true, over);
        QTest::qWait(over ? 160 : 120);
        DropGlow* g = glowOf(window);
        const bool shards = mode == MotionMode::PARTICLES || mode == MotionMode::FIRE;
        check(g && litOutside(g) >= (shards ? 25 : 60), qPrintable(QStringLiteral("%1 %2: its look lights round it")
                                                                       .arg(k.name, over ? "hovered" : "available")));
        if (g && shards) check(g->shardsLive() > 0 && g->isAnimated(), "…shards flying round it, the canvas's too");
        if (g && shards && !over) {
          int layers = 0;
          for (QWidget* w : window.findChildren<QWidget*>())
            layers += dynamic_cast<ShardLayer*>(w) && w->isVisible() && w->geometry() == window.rect();
          check(layers >= 1, "…on a window-wide layer, no margin clipping their reach");
        }
        if (g && k.w == cell) check(g->bodyRect().height() < cell->height(), "…traced from what the viewport shows of it");
      }
      clearDropTargets();
      check(!glowOf(window), "cleared, the glow goes");
    }
    QTest::qWait(80);
    check(FramePulse::instance().size() == baseline && !dropGlowsBeating(), "…and its steps leave the pulse");

    // A value chip riding the pointer wears the ghost's look: shards round it, a neon tube, or nothing.
    const int widgets = window.findChildren<QWidget*>().size();
    QWidget* chip = valueChip(&window, QStringLiteral("Dashed"), QStringLiteral("chip"));
    for (int i = 0; i < 12; ++i) {
      followPointer(chip, window.mapToGlobal(QPoint(200 + 20 * i, 300)));
      QTest::qWait(16);
    }
    int chipShards = 0, litRound = 0;
    for (QWidget* w : window.findChildren<QWidget*>()) {
      if (auto* l = dynamic_cast<ShardLayer*>(w)) chipShards += l->live();
      if (w->isVisible() && w->geometry() == chip->geometry().adjusted(-12, -12, 12, 12)) ++litRound;   // its 12px tube
    }
    const bool shards = mode == MotionMode::PARTICLES || mode == MotionMode::FIRE;
    check(shards ? chipShards > 0 : chipShards == 0, "a chip throws shards exactly in a particle mode");
    check((mode == MotionMode::NEON) == (litRound > 0), "…and a neon tube round it exactly under Neon");
    delete chip;
    QTest::qWait(40);
    check(window.findChildren<QWidget*>().size() == widgets && FramePulse::instance().size() == baseline,
          "the chip's look goes with it, its steps off the pulse");
  }
  return failures ? 1 : 0;
}
