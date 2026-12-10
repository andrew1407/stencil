#include "SelectionPanel.hpp"
#include "selectionPanelParts.hpp"
#include "iconSet.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QWidget>
#include <algorithm>
#include <cmath>

namespace stencil::gui {

  namespace {
    // A pixel coordinate as the browser's coordRows.js shows it: Math.round, half up, so -0.5 reads 0.
    QString pxText(double v) { return QString::number(static_cast<qint64>(std::floor(v + 0.5))); }
  }  // namespace

  // Browser .row-highlighted: a soft accent wash, where a skin has none of its own.
  QBrush SelectionPanel::rowWash(bool picked) const {
    if (const QColor skin = support::skinLook().rowWash(picked, palette()); skin.isValid()) return skin;
    QColor tint = palette().color(QPalette::Highlight);
    tint.setAlpha(45);
    return QBrush(tint);
  }
  QBrush SelectionPanel::rowInk() const {
    const QColor skin = support::skinLook().ink(support::SkinLookStrategy::Ink::PICKED_ROW_WORDS, support::skinDark());
    return QBrush(skin.isValid() ? skin : palette().color(QPalette::HighlightedText));
  }

  void SelectionPanel::setCanvasHover(int pointRow, int lineRow) {
    // setBackground fires itemChanged, so updating guards it from reading as a coordinate edit
    // (browser .row-highlighted).
    if (points && pointRow != canvasHoverPointRow) {
      const bool wasUpdating = updating;
      updating = true;
      const QBrush wash = isEmptyRow(points, pointRow) ? emptyWash() : rowWash(false);
      const auto paintRow = [this, &wash](int r, bool on) {
        if (r < 0 || r >= points->rowCount()) return;
        for (int c = 0; c < COL_COUNT; ++c)
          if (auto* cell = points->item(r, c)) {
            cell->setBackground(on ? wash : QBrush());
            cell->setData(HOVERED_ROLE, on && !isEmptyRow(points, r));
          }
      };
      paintRow(canvasHoverPointRow, false);
      paintRow(pointRow, true);
      canvasHoverPointRow = pointRow;
      updating = wasUpdating;
    }
    if (lines && lineRow != canvasHoverLineRow) {
      const int prev = canvasHoverLineRow;
      canvasHoverLineRow = lineRow;
      styleLineRow(prev);
      styleLineRow(lineRow);
    }
  }

  void SelectionPanel::addPointDelButton(int r) {
    auto* del = new QPushButton(points);
    del->setObjectName("pointDelBtn");
    del->setFlat(true);
    del->setCursor(Qt::PointingHandCursor);
    del->setToolTip("Remove point");
    del->setIcon(binIcon());
    connect(del, &QPushButton::clicked, this, [this, r] {
      // A QTableWidget row has no widget — scatter its rect.
      const QRect rowRect(0, points->rowViewportPosition(r),
                          points->viewport()->width(), points->rowHeight(r));
      DisintegrateOverlay::overRect(points->viewport(), rowRect, window());
      emit pointDeleteRequested(r);
    });
    points->setCellWidget(r, COL_DEL, centeredCell(del, points));
    pointRowsMade.insert(r);
  }

  // Past LAZY_ROWS a row's bin is made once it is on screen and dropped once it is well off it; a
  // shorter table has every row's, a row kept from a longer one included.
  void SelectionPanel::materializePointRows() {
    if (!points || points->rowCount() == 0 || isEmptyRow(points, 0)) return;
    const bool lazy = points->rowCount() > LAZY_ROWS;
    const auto shown = lazy ? shownRows(points) : std::pair{0, points->rowCount() - 1};
    for (int r = shown.first; r <= shown.second; ++r)
      if (!points->cellWidget(r, COL_DEL)) addPointDelButton(r);
    if (lazy) dropRowWidgetsOutside(points, pointRowsMade, shown);
  }

  void SelectionPanel::showLine(const core::Line* line, int selectedPoint,
                                const std::vector<PageRow>& pageRows) {
    const int n = line ? static_cast<int>(line->points.size()) : 0;
    // The rows a line already lists are rewritten in place (browser coordRows.js); the empty
    // state, or an editor open in a cell, is rebuilt from nothing as every row once was.
    const auto editorOpen = [this] {   // a cell's editor is a line edit the delegate puts in the viewport
      for (const QLineEdit* e : points->viewport()->findChildren<QLineEdit*>()) if (e->isVisible()) return true;
      return false;
    };
    const bool reuse = n > 0 && points->rowCount() > 0 && !isEmptyRow(points, 0) && !editorOpen();
    if (!reuse) {
      points->clearSpans();    // the empty-state row spans the table; a real one must not
      pointRowsMade.clear();
      clearRows(points);  // rows only (NOT clear() — that would drop the header labels)
    }

    if (!line || line->points.empty()) { showEmptyPoints(); return; }
    points->horizontalHeader()->show();   // …and back once there are rows to head
    points->setShowGrid(true);

    // `updating` suppresses itemChanged while cells are set; X/Y editable px, page read-only.
    // Mirrors browser coordTable.js.
    updating = true;
    const int keep = std::min(points->rowCount(), n);
    for (int r = n; r < points->rowCount(); ++r)
      for (int c = 0; c < points->columnCount(); ++c)
        if (points->cellWidget(r, c)) points->removeCellWidget(r, c);
    points->setRowCount(n);
    pointRowsMade.erase(pointRowsMade.lower_bound(n), pointRowsMade.end());
    points->clearSelection();
    for (int r = 0; r < keep; ++r) {
      const auto& p = line->points[static_cast<std::size_t>(r)];
      const PageRow page = r < static_cast<int>(pageRows.size()) ? pageRows[static_cast<std::size_t>(r)] : PageRow{};
      const QString text[] = {QString::number(r + 1), pxText(p.x), pxText(p.y), page.x, page.y};
      const int cols[] = {COL_INDEX, COL_X, COL_Y, COL_PAGE_X, COL_PAGE_Y};
      for (int k = 0; k < 5; ++k) {
        QTableWidgetItem* it = points->item(r, cols[k]);
        it->setText(text[k]);
        it->setBackground(QBrush());   // a rebuilt row carries no hover wash
      }
    }
    for (std::size_t i = static_cast<std::size_t>(keep); i < line->points.size(); ++i) {
      const auto& p = line->points[i];
      const int r = static_cast<int>(i);
      auto* idx = new QTableWidgetItem(QString::number(i + 1));
      idx->setFlags(Qt::ItemIsEnabled);
      idx->setTextAlignment(Qt::AlignCenter);
      points->setItem(r, COL_INDEX, idx);
      auto* xi = new QTableWidgetItem(pxText(p.x));
      xi->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
      xi->setToolTip("Double-click to edit X (px)");
      points->setItem(r, COL_X, xi);
      auto* yi = new QTableWidgetItem(pxText(p.y));
      yi->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
      yi->setToolTip("Double-click to edit Y (px)");
      points->setItem(r, COL_Y, yi);
      // Page coordinates as their own two columns, like the browser's `X cm` / `Y cm`.
      const PageRow page = i < pageRows.size() ? pageRows[i] : PageRow{};
      for (const auto& [col, text] : {std::pair{COL_PAGE_X, page.x}, std::pair{COL_PAGE_Y, page.y}}) {
        auto* pg = new QTableWidgetItem(text);
        pg->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        points->setItem(r, col, pg);
      }
      if (n <= LAZY_ROWS) addPointDelButton(r);
    }
    showNewestFirst(points);   // after the cells: its one relayout comes once they are all written
    materializePointRows();
    if (selectedPoint >= 0 && selectedPoint < points->rowCount())
      points->selectRow(selectedPoint);
    fitTableRows(points);
    updating = false;
  }
}

