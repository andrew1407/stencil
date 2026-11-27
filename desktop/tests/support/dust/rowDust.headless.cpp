// Headless checks for support/dust/rowDust.hpp: an effect set on an arriving row while its gather
// waits for the slide replaces the row's veil, and the gather and its lift leave that effect alone.
#include "../../../src/support/dust/rowDust.hpp"
#include "../../../src/support/motionPrefs.hpp"

#include <QApplication>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPointer>
#include <QTest>
#include <QVariantAnimation>
#include <QVBoxLayout>

#include "../check.hpp"

using namespace stencil::gui;

int main(int argc, char** argv) {
  qunsetenv("STENCIL_NO_ANIM");
  QApplication app(argc, argv);
  stencil::support::setMotionMode(stencil::support::motionModeFromKey(QStringLiteral("particles")));
  QWidget host;
  auto* column = new QVBoxLayout(&host);
  auto* row = new QLabel(QStringLiteral("an arriving row"), &host);
  row->hide();
  column->addWidget(row);
  column->addStretch(1);
  host.resize(240, 120);
  host.show();
  check(QTest::qWaitForWindowExposed(&host), "the window is on show");

  check(showDustRow(row, true), "the row heads open");
  auto* slide = row->findChild<QVariantAnimation*>(QStringLiteral("stencilRowDustSlide"));
  check(slide != nullptr, "on a slide of its own");
  check(qobject_cast<QGraphicsOpacityEffect*>(row->graphicsEffect()) != nullptr, "veiled while it slides");
  // The veil goes first, then a new effect: an allocator handing back the veil's address must not fool the gather.
  row->setGraphicsEffect(nullptr);
  QPointer<QGraphicsOpacityEffect> other = new QGraphicsOpacityEffect;
  other->setOpacity(0.5);
  row->setGraphicsEffect(other);
  check(QTest::qWaitFor([&slide] { return !slide || slide->state() == QAbstractAnimation::Stopped; }, 3000), "the slide ends");
  QTest::qWait(50);
  check(other && row->graphicsEffect() == other.data(), "the gather lifts no effect but its own veil");
  check(other && other->isEnabled() && qFuzzyCompare(other->opacity(), 0.5), "and leaves the new one as it was set");
  check(row->isVisible(), "the row stands open");
  return failures ? 1 : 0;
}
