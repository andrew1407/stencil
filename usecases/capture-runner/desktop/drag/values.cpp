// The value drags under usecases/docs/desktop/img, filmed step by step for desktop.mjs: a colour onto the
// canvas, a Lines row and a Lines title; a Line style lifted closed and a row out of its list; the Points
// box onto the canvas; a thickness from one row's cell to another's and the toolbar's onto the canvas.
// Driven as tests/app/drag/valueDragGui.hpp drives the suites, so the real drag machines run.
#include "../captureStrip.hpp"

#include "CanvasWidget.hpp"
#include "SearchCombo.hpp"
#include "SelectionPanel.hpp"
#include "app/drag/iconDragGui.hpp"

#include <QCheckBox>
#include <QLineEdit>
#include <QListView>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>

using namespace stencil::gui;
using namespace stencil::guitest;

namespace {
  constexpr int STEPS = 12;                  // frames along one carry
  constexpr int THICK_COL = 3;               // selectionPanelParts.hpp LineCol

  // One drag through the app's own machine: pressed on `src` at `from`, carried from point to point, let go.
  struct Carry {
    Strip& strip;
    QWidget* src;
    QPoint at;
    // Pressed and moved past the slop in one turn, as the suites lift: a closed list would open on a press left alone.
    Carry(Strip& strip, QWidget* src, const QPoint& from) : strip(strip), src(src), at(from + QPoint(0, 14)) {
      iconMouse(src, QEvent::MouseButtonPress, from);
      iconMouse(src, QEvent::MouseMove, at);
      strip.press(at);
      strip.grabbing(true);
      strip.frame(3);
    }
    Carry& to(const QPoint& end, int hold = DWELL) {
      const QPoint from = at;
      for (int i = 1; i <= STEPS; ++i) {
        const double t = double(i) / STEPS, ease = t * t * (3 - 2 * t);
        at = from + (end - from) * ease;
        strip.point(at);
        iconMouse(src, QEvent::MouseMove, at);
        strip.grabbing(true);
        strip.frame();
      }
      pumpFor(150);
      strip.frame(hold);
      return *this;
    }
    void drop() {
      strip.grabbing(false);
      iconMouse(src, QEvent::MouseButtonRelease, at);
      QApplication::processEvents();
      pumpFor(250);
      strip.frame(DWELL);
    }
  };

  QPoint mid(const QWidget* w) { return w->mapToGlobal(w->rect().center()); }
  QPoint cell(QTableWidget* t, int row, int col) {
    return t->viewport()->mapToGlobal(t->visualRect(t->model()->index(row, col)).center());
  }
  QWidget* rowChip(SelectionPanel* panel, int row) {
    return panel->lineSwatchCell(row)->findChild<QWidget*>(QStringLiteral("linesSwatch"));
  }
  QPoint rowOf(SearchComboBox* c, const QString& value) {
    QListView* list = c->popupList();
    for (int r = 0; r < list->model()->rowCount(); ++r)
      if (list->model()->index(r, 0).data(Qt::UserRole).toString() == value)
        return list->viewport()->mapToGlobal(list->visualRect(list->model()->index(r, 0)).center());
    return {};
  }

  // One clip: a rest, `body`'s drags, a rest on the result.
  void filmed(QWidget* win, const char* name, const std::function<void(Strip&)>& body) {
    Strip strip(win, QLatin1String(name));
    strip.frame(DWELL / 2);
    body(strip);
    strip.frame(DWELL);
    std::printf("  %s/ (frames)\n", name);
  }
}  // namespace

void MainWindowGuiTest::valueDragShots(MainWindow& win, const ShotSet& shots) {
  if (!shots.hasAny({"drag-color", "drag-select", "drag-check", "drag-number"})) return;
  auto* canvas = win.findChild<CanvasWidget*>();
  const auto dress = [&](bool points, stencil::core::Lines with) {
    useProject(win, "cat", "Cat sketch", subject());
    win.acts.showLines->setChecked(true);
    win.acts.showPoints->setChecked(points);
    win.acts.panel->setChecked(true), win.selPanel->show();
    if (auto* tabs = win.selPanel->findChild<QTabWidget*>()) tabs->setCurrentIndex(1);   // the Lines tab
    canvas->commitLines(std::move(with)), canvas->deselect();
    fit(win);
    pumpFor(400), clearToasts(&win);
  };
  const QPoint onCanvas = inCanvas(win.scroll, 0.5, 0.45);
  const QColor colorWas = win.tools.lineColorValue;   // the drops below set the toolbar's own values: later shots want them back
  const int styleWas = win.tools.lineStyle->currentIndex(), thickWas = win.tools.lineThickness->value();

  // The toolbar's colour over the canvas, then onto a row; a row's chip onto the Point title.
  if (shots.has("drag-color")) {
    dress(true, catLines());
    win.settings.defaultColor = QStringLiteral("#ec4899");
    win.tools.lineColorValue = QColor("#ec4899");
    win.updateColorSwatch(win.tools.lineColorBtn, QColor("#ec4899"));
    filmed(&win, "drag-color", [&](Strip& strip) {
      Carry(strip, win.tools.lineColorBtn, mid(win.tools.lineColorBtn)).to(onCanvas).to(mid(rowChip(win.selPanel, 1))).drop();
      Carry(strip, rowChip(win.selPanel, 0), mid(rowChip(win.selPanel, 0))).to(mid(win.selPanel->lineHeadZone(true))).drop();
    });
  }

  // Line style lifted closed as a chip onto the canvas, then a row of its open list onto the canvas.
  if (shots.has("drag-select")) {
    dress(false, catLines());
    auto* style = static_cast<SearchComboBox*>(win.tools.lineStyle);
    style->setCurrentIndex(style->findData(QStringLiteral("dotted")));
    pumpFor(200);
    filmed(&win, "drag-select", [&](Strip& strip) {
      Carry(strip, style, mid(style)).to(onCanvas).drop();
      strip.press(mid(style));
      style->showPopup();
      pumpFor(400);
      strip.frame(DWELL / 2);
      QWidget* port = style->popupList()->viewport();
      Carry(strip, port, rowOf(style, QStringLiteral("dashed"))).to(onCanvas).drop();
      style->hidePopup();
      pumpFor(300);
    });
  }

  // The Points box onto the canvas: the points show while it hovers, and stay once it drops.
  if (shots.has("drag-check")) {
    stencil::core::Lines cat = catLines();
    for (auto& l : cat) l.pointSize = 9;
    dress(false, cat);
    QCheckBox* box = win.tools.showPointsCheck;
    filmed(&win, "drag-check", [&](Strip& strip) {
      Carry(strip, box, mid(box)).to(onCanvas, DWELL * 2).drop();
    });
  }

  // The ear's thickness onto the jaw's cell, then the toolbar's thickness onto the canvas.
  if (shots.has("drag-number")) {
    stencil::core::Lines cat = catLines();
    cat[0].thickness = 10;
    dress(false, cat);
    filmed(&win, "drag-number", [&](Strip& strip) {
      QTableWidget* table = win.selPanel->linesTable();
      const int thick = table->item(0, THICK_COL)->data(Qt::EditRole).toInt() == 10 ? 0 : 1;
      Carry(strip, table->viewport(), cell(table, thick, THICK_COL)).to(cell(table, 1 - thick, THICK_COL)).drop();
      win.tools.lineThickness->setValue(2);
      QWidget* field = win.tools.lineThickness->findChild<QLineEdit*>();
      Carry(strip, field, mid(field)).to(onCanvas).drop();
    });
  }
  win.acts.showPoints->setChecked(false);
  win.settings.defaultColor = colorWas.name();
  win.tools.lineColorValue = colorWas;
  win.updateColorSwatch(win.tools.lineColorBtn, colorWas);
  win.tools.lineStyle->setCurrentIndex(styleWas);
  win.tools.lineThickness->setValue(thickWas);
}
