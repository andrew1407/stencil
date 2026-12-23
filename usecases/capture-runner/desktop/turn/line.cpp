// The line-turn clip under usecases/docs/desktop/img: the picked line turned by Ctrl+Shift+wheel about its centre,
// the same about the point picked in the Points tab, then Ctrl+Alt+wheel about the cursor. Each turn goes out
// and comes back. The jaw line here; the browser's twin, browser/gesture/lineTurn.mjs, turns the ear.
#include "../captureStrip.hpp"

#include "CanvasWidget.hpp"
#include "SelectionPanel.hpp"

#include <QScrollArea>
#include <QTabWidget>
#include <QTableWidget>
#include <QTest>
#include <QWheelEvent>

using namespace stencil::gui;

namespace {
  constexpr int TICKS = 16;        // 3° each, so 48° out and 48° back
  constexpr int PER_FRAME = 2;     // ticks between two frames
  constexpr int GLIDE_STEPS = 4;   // frames along one move of the pointer
  constexpr int NOTCH = 120;       // one wheel notch, in angleDelta's eighths of a degree
  constexpr int POINT = 0;         // the jaw's left end
}  // namespace

void MainWindowGuiTest::lineTurnShot(MainWindow& win, const ShotSet& shots) {
  if (!shots.has("line-turn")) return;
  auto* canvas = win.findChild<CanvasWidget*>();
  useProject(win, "cat", "Cat sketch", subject());
  win.acts.showLines->setChecked(true);
  win.acts.showPoints->setChecked(true);
  win.acts.panel->setChecked(true), win.selPanel->show();
  auto* tabs = win.selPanel->findChild<QTabWidget*>();
  tabs->setCurrentIndex(0);   // the Points tab
  stencil::core::Lines cat = catLines();
  cat[1].style = "solid", cat[1].thickness = 8;   // the selection's yellow halo shows through thin dashes
  canvas->commitLines(cat), canvas->deselect();
  fit(win);
  pumpFor(400), clearToasts(&win);

  Strip strip(&win, QStringLiteral("line-turn"));
  const auto spot = [&](double fx, double fy) {
    return canvas->mapToGlobal(QPoint(int(canvas->width() * fx), int(canvas->height() * fy)));
  };
  QPoint last = spot(0.15, 0.5);
  const auto glide = [&](const QPoint& to) {
    const QPoint from = last;
    for (int i = 1; i <= GLIDE_STEPS; ++i) {
      last = from + (to - from) * (double(i) / GLIDE_STEPS);
      strip.point(last);
      strip.frame();
    }
  };
  const auto turn = [&](Qt::KeyboardModifiers mods, int first) {   // a notch toward the user, below zero, turns clockwise
    for (const int delta : {first, -first}) {
      for (int i = 0; i < TICKS; ++i) {
        QWheelEvent ev(canvas->mapFromGlobal(QPointF(last)), QPointF(last), QPoint(), QPoint(0, delta),
                       Qt::NoButton, mods, Qt::NoScrollPhase, false);
        QApplication::sendEvent(canvas, &ev);
        if (i % PER_FRAME == PER_FRAME - 1) strip.frame();
      }
      pumpFor(100), clearToasts(&win);
      strip.frame(DWELL / 5);
    }
  };

  strip.point(last);
  strip.frame(DWELL / 5);
  glide(spot(0.7052, 0.6274));   // on the jaw's stroke: picks it
  strip.press(last);
  QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, canvas->mapFromGlobal(last));
  pumpFor(300);   // the selected-line bar opens and takes height from the canvas
  fit(win);
  pumpFor(100), clearToasts(&win);
  strip.frame(DWELL / 5);
  glide(spot(0.15, 0.5));
  turn(Qt::ControlModifier | Qt::ShiftModifier, -NOTCH);

  auto* table = qobject_cast<QTableWidget*>(tabs->widget(0));
  if (!table) table = tabs->widget(0)->findChild<QTableWidget*>();
  const QPoint row = table->visualRect(table->model()->index(POINT, 0)).center();
  glide(table->viewport()->mapToGlobal(row));
  strip.press(last);
  QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier, row);
  pumpFor(150);
  strip.frame(DWELL / 5);
  glide(spot(0.15, 0.5));
  turn(Qt::ControlModifier | Qt::ShiftModifier, NOTCH);   // up, as down would swing the jaw off the picture

  glide(spot(0.5, 0.25));
  strip.frame(DWELL / 5);
  turn(Qt::ControlModifier | Qt::AltModifier, -NOTCH);
  strip.frame(DWELL / 2);
  canvas->deselect();
  pumpFor(200);
  std::printf("  line-turn/ (frames)\n");
}
