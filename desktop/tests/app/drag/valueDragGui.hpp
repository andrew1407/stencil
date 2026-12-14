#pragma once
// Driving the value drags on the live window, for the valueDrag and colorPreview suites: two lines on the Lines
// tab, a press carried out of a table cell, the spots lit, and the zone over a table title. The window's own
// parts are reached from the befriended test class, so VALUE_DRAG_HELPERS goes inside it.
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include <QDir>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>

namespace stencil::guitest {

  // selectionPanelParts.hpp LineCol.
  enum { LINE_CHIP_COL = 2, THICK_COL = 3, POINT_CHIP_COL = 4, SIZE_COL = 5 };

  inline QPoint cellAt(QTableWidget* t, int row, int col) {
    return t->viewport()->mapToGlobal(t->visualRect(t->model()->index(row, col)).center());
  }
  inline QWidget* chipAt(QTableWidget* t, int row, int col) {
    return t->cellWidget(row, col)->findChild<QWidget*>(
        QLatin1String(col == POINT_CHIP_COL ? "linesPointSwatch" : "linesSwatch"));
  }
  inline bool litNow(const QWidget* w) { return w && w->property(support::DROP_TARGET_PROPERTY).toBool(); }
  inline QWidget* fieldOf(QSpinBox* spin) { return spin->findChild<QLineEdit*>(); }

  // Pressed on the source at `from` and carried to `off`, past the slop: the drag is live after this.
  inline void liftAt(QWidget* source, const QPoint& from, const QPoint& off) {
    iconMouse(source, QEvent::MouseButtonPress, from);
    iconMouse(source, QEvent::MouseMove, off);
  }

  inline void escapeIn(QWidget& win) {
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&win, &esc);
    QApplication::processEvents();
  }

  inline void shotTo(QWidget& win, const char* name) {
    const QString dir = qEnvironmentVariable("STENCIL_DRAG_SHOTS");
    if (dir.isEmpty()) return;
    QDir().mkpath(dir);
    win.grab().save(dir + QLatin1Char('/') + QLatin1String(name) + QStringLiteral(".png"));
  }

}  // namespace stencil::guitest

// Two lines, red at 3 px with 6 px points and blue at 5 / 8 with green points, the Lines tab on screen; the
// header row's empty middle is off every target.
#define VALUE_DRAG_HELPERS                                                                                       \
  static QTableWidget* linesOf(MainWindow& win) { return win.selPanel->linesTable(); }                          \
  static QWidget* portOf(MainWindow& win) { return linesOf(win)->viewport(); }                                  \
  static QPoint canvasMid(const MainWindow& win) { return win.scroll->mapToGlobal(win.scroll->rect().center()); } \
  static QPoint offTargets(const MainWindow& win) {                                                             \
    return win.tools.headerToolbar->mapToGlobal(QPoint(win.tools.headerToolbar->width() / 2, 12));             \
  }                                                                                                             \
  static QWidget* headZone(MainWindow& win, bool point) { return win.selPanel->lineHeadZone(point); }           \
  static QPoint headAt(MainWindow& win, bool point) { return iconCentre(headZone(win, point)); }                \
  static void liftCell(MainWindow& win, int row, int col) {                                                     \
    liftAt(portOf(win), cellAt(linesOf(win), row, col), offTargets(win));                                       \
  }                                                                                                             \
  static void liftField(QSpinBox* spin, const MainWindow& win) {                                                \
    liftAt(fieldOf(spin), iconCentre(fieldOf(spin)), offTargets(win));                                          \
  }                                                                                                             \
  static bool seedLines(MainWindow& win) {                                                                      \
    if (!openLoaded(win)) return false;                                                                         \
    win.resize(1000, 600);                                                                                      \
    win.move(-100, 0);   /* the offscreen screen is 800 px wide: the fields and the panel's chips on it */          \
    stencil::core::Line a, b;                                                                                   \
    a.points = {{20, 20}, {80, 60}, {140, 30}};                                                                 \
    b.points = {{40, 120}, {200, 40}};                                                                          \
    a.color = "#ff0000", a.thickness = 3, a.pointSize = 6;                                                      \
    b.color = "#0000ff", b.thickness = 5, b.pointSize = 8, b.pointColor = "#22c55e";                            \
    win.canvas->commitLines({a, b});                                                                            \
    win.acts.showPoints->setChecked(true);                                                                      \
    win.acts.showLines->setChecked(true);                                                                       \
    win.selPanel->show();                                                                                       \
    if (auto* tabs = win.selPanel->findChild<QTabWidget*>()) tabs->setCurrentIndex(1);                          \
    settleLayout(&win, 150);                                                                                    \
    return linesOf(win)->isVisible() && linesOf(win)->rowCount() == 2;                                          \
  }
