// The standard edits, filmed step by step for the GIFs desktop.mjs assembles: the Siamese's ear and
// jaw clicked in point by point, the ear picked by a click on its stroke and the pointer resting on a
// point and on a stroke for their tooltips; and a rectangle dragged round the eyes in Rect mode and filled,
// then the right ear clicked round and closed on its first point into a filled area. Clicks go through
// QTest the way tests/canvas/MainWindow.canvas.gui.cpp draws, so the real drawing path runs.
#include "captureStrip.hpp"

#include "CanvasWidget.hpp"
#include "app/drag/iconDragGui.hpp"

#include <QComboBox>
#include <QMouseEvent>
#include <QSpinBox>
#include <QTest>
#include <QToolButton>

using namespace stencil::gui;

namespace {
  // A point inside the canvas, as a fraction of the picture at its fitted size.
  QPoint at(QWidget* canvas, const QPointF& f) {
    return QPoint(int(canvas->width() * f.x()), int(canvas->height() * f.y()));
  }

  void mouse(QWidget* canvas, QEvent::Type type, const QPoint& local, Qt::MouseButtons held) {
    QMouseEvent ev(type, QPointF(local), QPointF(canvas->mapToGlobal(local)),
                   type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, held, Qt::NoModifier);
    QApplication::sendEvent(canvas, &ev);
  }
}  // namespace

void MainWindowGuiTest::editingShots(MainWindow& win, const ShotSet& shots) {
  if (!shots.hasAny({QStringLiteral("edit-draw"), QStringLiteral("draw-shapes")})) return;
  auto* canvas = win.findChild<CanvasWidget*>();
  // New lines in yellow, 4 px, points following: red or blue sinks into the cat's black and charcoal.
  const auto useYellow = [&] {   // each shot starts on it: edit-draw leaves its own last pick
    win.settings.defaultPointColor.clear();
    win.tools.lineColorValue = QColor("#facc15");
    win.updateColorSwatch(win.tools.lineColorBtn, win.tools.lineColorValue);
    win.settings.defaultColor = win.tools.lineColorValue.name(QColor::HexRgb);
    win.updateColorSwatch(win.tools.pointColorBtn, win.parts.styleControls.effectiveDefaultPointColor());
    win.tools.lineThickness->setValue(4);
    win.parts.styleControls.onLineStyleControlChanged();
  };
  const auto prepare = [&](const char* id, const char* name, const QImage& picture) {
    useYellow();
    useProject(win, id, name, picture);
    canvas->setLines({});
    win.acts.showLines->setChecked(true);
    win.acts.showPoints->setChecked(true);
    fit(win);
    pumpFor(300);
    clearToasts(&win);
  };

  if (shots.has("edit-draw")) {
    const QImage cat(envOr("STENCIL_DOCS_PORTRAIT_FILE", ""));
    if (cat.isNull()) std::printf("  edit-draw SKIPPED (STENCIL_DOCS_PORTRAIT_FILE unset)\n");
    else {
      prepare("siamese", "Siamese", cat);   // the portrait cut desktop.mjs renders
      editDrawShot(win);
    }
  }

  if (shots.has("draw-shapes")) {
    prepare("cat", "Cat sketch", subject());
    Strip strip(&win, QStringLiteral("draw-shapes"));
    const auto settle = [&](int frames) {
      pumpFor(150);
      clearToasts(&win);
      strip.frame(frames);
    };
    // The toolbar's Line / Rect toggle, pressed where a reader would press it.
    const auto toggleMode = [&] {
      strip.press(stencil::guitest::iconCentre(win.tools.drawModeBtn));
      win.tools.drawModeBtn->click();
      settle(DWELL / 2);
    };
    strip.frame(DWELL / 2);
    toggleMode();
    // Rect mode: a press, a drag, a release is one rectangle, round the eyes (config/browser.json's draw-shapes).
    const QPoint from = at(canvas, {0.33, 0.43}), to = at(canvas, {0.67, 0.66});
    strip.press(canvas->mapToGlobal(from));
    mouse(canvas, QEvent::MouseButtonPress, from, Qt::LeftButton);
    for (int i = 1; i <= 10; ++i) {
      const QPoint step = from + (to - from) * (i / 10.0);
      strip.point(canvas->mapToGlobal(step));
      mouse(canvas, QEvent::MouseMove, step, Qt::LeftButton);
      settle(1);
    }
    mouse(canvas, QEvent::MouseButtonRelease, to, Qt::NoButton);
    settle(DWELL / 2);
    canvas->selectLineByIndex(0);
    canvas->setSelectedLineFill(QStringLiteral("#4ade805a"));   // the jaw's light green at 90
    settle(DWELL / 2);
    canvas->deselect();
    // Back to Line mode: the right ear clicked round, and a click on its first point closes it into an area.
    toggleMode();
    win.acts.startDraw->trigger();
    for (const QPointF& f : {QPointF(0.6875, 0.368), QPointF(0.6563, 0.1031), QPointF(0.5625, 0.2577), QPointF(0.6875, 0.368)}) {
      strip.press(canvas->mapToGlobal(at(canvas, f)));
      QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, at(canvas, f));
      settle(4);
    }
    settle(DWELL / 2);
    canvas->selectLineByIndex(1);
    canvas->setSelectedLineFill(QStringLiteral("#f59e0b6e"));   // the browser's amber at 110
    settle(DWELL * 2);
    std::printf("  draw-shapes/ (frames)\n");
  }
}

// Fractions of config/siamese.svg's portrait cut (679x960): the features config/browser.json's edit-draw
// clicks on the landscape picture. A portrait page, and a window tall enough to show it, for this clip alone.
void MainWindowGuiTest::editDrawShot(MainWindow& win) {
  auto* canvas = win.findChild<CanvasWidget*>();
  const QSize window = win.size();
  win.resize(window.width(), 1080);
  const auto fitTo = [&](const char* mode) { win.tools.pageFit->setCurrentIndex(win.tools.pageFit->findData(QString::fromLatin1(mode))); };
  fitTo("fitPortrait");
  fit(win);
  pumpFor(300);
  Strip strip(&win, QStringLiteral("edit-draw"));
  const auto settle = [&](int frames) {
    pumpFor(120);
    clearToasts(&win);
    strip.frame(frames);
  };
  const auto useColor = [&](const char* hex) {
    win.tools.lineColorValue = QColor(hex);
    win.updateColorSwatch(win.tools.lineColorBtn, win.tools.lineColorValue);
    win.settings.defaultColor = win.tools.lineColorValue.name(QColor::HexRgb);
    win.parts.styleControls.onLineStyleControlChanged();
  };
  // The pointer travels to each spot in a few steps, the canvas hearing every move as a hover.
  QPoint last = canvas->mapToGlobal(at(canvas, {0.02, 0.5}));
  const auto glide = [&](const QPointF& f) {
    const QPoint to = canvas->mapToGlobal(at(canvas, f));
    for (int i = 1; i <= 5; ++i) {
      const QPoint step = last + (to - last) * (i / 5.0);
      strip.point(step);
      mouse(canvas, QEvent::MouseMove, canvas->mapFromGlobal(step), Qt::NoButton);
      settle(1);
    }
    last = to;
  };
  const auto clickAt = [&](const QPointF& f) {
    glide(f);
    strip.press(last);
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, at(canvas, f));
    settle(3);
  };
  strip.frame(DWELL);
  const std::initializer_list<std::initializer_list<QPointF>> lines = {
    {{0.2349, 0.401}, {0.2791, 0.2135}, {0.4116, 0.3229}},
    {{0.1612, 0.5156}, {0.2585, 0.6563}, {0.5, 0.7031}, {0.7415, 0.6563}, {0.8387, 0.5156}}};
  const char* colors[] = {"#facc15", "#4ade80"};
  int n = 0;
  for (const auto& line : lines) {
    useColor(colors[n++]);
    win.acts.startDraw->trigger();
    settle(2);
    for (const QPointF& f : line) clickAt(f);
    win.acts.stopDraw->trigger();
    settle(DWELL / 2);
  }
  clickAt({0.3454, 0.2682});   // on the ear's stroke: picks it
  glide({0.5, 0.3528});           // and off it at once, before its tooltip's wait runs out
  settle(DWELL / 2);
  for (const QPointF& f : {QPointF(0.2791, 0.2135), QPointF(0.8239, 0.5365)}) {
    glide(f);
    pumpFor(400);   // HoverTip's 200 ms wait, and the tooltip's own arrival
    settle(DWELL + 3);
  }
  settle(DWELL / 2);
  fitTo("crop");
  win.resize(window);
  std::printf("  edit-draw/ (frames)\n");
}
