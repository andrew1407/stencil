// The Lines tab's per-row name and eye, a hidden line's dimmed row, and the row restyle hover and
// selection share (browser ui/panel/lines/list.js nameCell / eyeCell and .lines-row-hidden).
#include "SelectionPanel.hpp"
#include "linesTableParts.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include <QGraphicsOpacityEffect>
#include <QHeaderView>
#include <algorithm>
#include <cmath>

namespace stencil::gui {

  namespace {
    // Browser .lines-row-hidden td: every cell but the eye, which stays the way back.
    constexpr double HIDDEN_ROW_OPACITY = 0.45;
    const QString NAME_TIP = QStringLiteral("Line name\nDouble-click to rename");
  }  // namespace

  void SelectionPanel::addLineNameCell(int i, const core::Line& ln) {
    auto* it = new QTableWidgetItem(ln.name.empty() ? QStringLiteral("Line %1").arg(i + 1)
                                                    : QString::fromStdString(ln.name));
    it->setData(NAME_ROLE, QString::fromStdString(ln.name));
    it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsEditable);
    it->setToolTip(NAME_TIP);
    QFont f = lines->font();
    f.setItalic(ln.name.empty());   // browser .lines-name-unset
    it->setFont(f);
    lines->setItem(i, LCOL_NAME, it);
  }

  void SelectionPanel::addLineEye(int i, bool hidden) {
    auto* eye = new LineEyeButton(hidden, i == eyeFlipRow, lines);
    connect(eye, &QPushButton::clicked, this, [this, i, hidden] {
      eyeFlipRow = i;
      emit lineHiddenToggled(i, !hidden);
    });
    lines->setCellWidget(i, LCOL_EYE, centeredCell(eye, lines));
  }

  void SelectionPanel::dimHiddenRow(int i) {
    if (QTableWidgetItem* it = lines->item(i, LCOL_INDEX)) it->setData(HIDDEN_ROLE, true);
    for (int c = 0; c < LCOL_COUNT; ++c) {
      QWidget* cell = c == LCOL_EYE ? nullptr : lines->cellWidget(i, c);
      if (!cell) continue;
      auto* fade = new QGraphicsOpacityEffect(cell);
      fade->setOpacity(HIDDEN_ROW_OPACITY);
      cell->setGraphicsEffect(fade);
    }
  }

  // Kept in one place so setCanvasHover can restyle two rows without rebuilding or scrolling.
  void SelectionPanel::styleLineRow(int i) {
    if (!lines || i < 0 || i >= lines->rowCount()) return;
    if (isEmptyRow(lines, i)) {
      if (QTableWidgetItem* it = lines->item(0, 0)) it->setBackground(i == canvasHoverLineRow ? emptyWash() : QBrush());
      return;
    }
    const bool sel = std::find(linesSelected.begin(), linesSelected.end(), i) !=
                     linesSelected.end();
    // A restyle is no edit: itemChanged would read a size cell's new wash as a typed value.
    QSignalBlocker quiet(lines);
    // Browser .lines-row-selected (the delegate strokes the outline) and .lines-row-hover.
    const bool hot = i == canvasHoverLineRow;
    const QBrush wash = (sel || hot) ? rowWash(sel) : QBrush();
    const QTableWidgetItem* index = lines->item(i, LCOL_INDEX);
    const bool hidden = index && index->data(HIDDEN_ROLE).toBool();
    const QColor muted = palette().color(QPalette::PlaceholderText);
    for (int c = 0; c < LCOL_COUNT; ++c)
      if (QTableWidgetItem* it = lines->item(i, c)) {
        it->setBackground(wash);
        it->setData(HOVERED_ROLE, hot && !sel);
        const bool unnamed = c == LCOL_NAME && it->data(NAME_ROLE).toString().isEmpty();
        QBrush ink = sel && support::skinTraits().hasPickedRowInk ? rowInk() : unnamed ? QBrush(muted) : QBrush();
        if (hidden) {
          QColor faded = ink.style() == Qt::NoBrush ? palette().color(QPalette::Text) : ink.color();
          faded.setAlphaF(faded.alphaF() * HIDDEN_ROW_OPACITY);
          ink = QBrush(faded);
        }
        it->setForeground(ink);
        it->setData(SELECTED_ROLE, sel);
      }
  }

  int SelectionPanel::lineSizeColumn(bool point) { return point ? LCOL_SIZE : LCOL_THICK; }

  QWidget* SelectionPanel::lineHeadZone(bool point) {
    if (!lines) return nullptr;
    QHeaderView* head = lines->horizontalHeader();
    QWidget*& zone = headZones[point ? 1 : 0];
    if (!zone) {
      zone = new QWidget(head);
      zone->setAttribute(Qt::WA_TransparentForMouseEvents);
      zone->setObjectName(point ? QStringLiteral("linesPointHeadZone") : QStringLiteral("linesLineHeadZone"));
    }
    const int first = point ? LCOL_POINT : LCOL_COLOR;
    zone->setGeometry(head->sectionViewportPosition(first), 0, head->sectionSize(first) + head->sectionSize(first + 1),
                      head->height());
    zone->show();
    return zone;
  }

  void SelectionPanel::previewLineSwatch(int row, bool point, const QColor& c) {
    QWidget* cell = lines && row >= 0 && row < lines->rowCount() ? lines->cellWidget(row, point ? LCOL_POINT : LCOL_COLOR) : nullptr;
    QWidget* chip = cell ? cell->findChild<QWidget*>(point ? QStringLiteral("linesPointSwatch") : QStringLiteral("linesSwatch")) : nullptr;
    if (chip) static_cast<LineChip*>(chip)->showColor(c);
  }

  void SelectionPanel::previewLineSize(int row, bool point, int value) {
    QTableWidgetItem* it = lines ? lines->item(row, lineSizeColumn(point)) : nullptr;
    if (!it || row >= static_cast<int>(builtRows.size())) return;
    const core::Line& own = builtRows[static_cast<std::size_t>(row)].first;
    QSignalBlocker quiet(lines);   // shown, not typed: itemChanged would read it as an edit
    it->setData(Qt::EditRole, value >= 0 ? value : int(std::lround(point ? own.pointSize : own.thickness)));
  }

}  // namespace stencil::gui
