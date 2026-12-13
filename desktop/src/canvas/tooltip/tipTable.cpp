#include "tipTable.hpp"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace stencil::gui {

  namespace {
    constexpr int CELL_PAD_X = 12, CELL_PAD_Y = 8;   // .tooltip-table th, td padding: 8px 12px
    constexpr int HINT_PX = 11;                      // tooltip.js showLine's hint: 11px, padding 4px 10px 6px
    const QMargins HINT_PAD(10, 4, 10, 6);

    QFont bold(QFont f) { f.setWeight(QFont::Bold); return f; }
    QFont hintFont(const TipLook& l) { QFont f = l.font; f.setPixelSize(HINT_PX); f.setWeight(QFont::Normal); return f; }

    struct HintWords { QString lead, key, tail; };
    HintWords hintWords(int n) { return {QStringLiteral("Hold "), QStringLiteral("Shift"), QStringLiteral(" for all %1 points").arg(n)}; }
    int hintWidth(const TipLook& l, int n) {
      const HintWords h = hintWords(n);
      const QFontMetrics fm(hintFont(l)), fb(bold(hintFont(l)));
      return fm.horizontalAdvance(h.lead) + fb.horizontalAdvance(h.key) + fm.horizontalAdvance(h.tail);
    }
  }  // namespace

  QRect TipLayout::cell(int row, int col) const {
    const int x = table.left() + 1 + std::accumulate(cols.begin(), cols.begin() + col, 0) + col;
    return QRect(x, table.top() + 1 + row * (rowH + 1), cols[col], rowH);
  }

  TipLayout layoutTipTable(const TipTable& t, const TipLook& look) {
    TipLayout lay;
    const QFontMetrics fm(look.font), fb(bold(look.font));
    int n = int(t.head.size());
    for (const QStringList& r : t.rows) n = std::max(n, int(r.size()));
    lay.cols.fill(0, n);
    for (int c = 0; c < t.head.size(); ++c) lay.cols[c] = fb.horizontalAdvance(t.head[c]);
    for (const QStringList& r : t.rows)
      for (int c = 0; c < r.size(); ++c) lay.cols[c] = std::max(lay.cols[c], (c == 0 ? fb : fm).horizontalAdvance(r[c]));
    for (int& w : lay.cols) w += 2 * CELL_PAD_X;
    lay.rowH = std::max(fm.height(), fb.height()) + 2 * CELL_PAD_Y;
    const int rows = 1 + int(t.rows.size());
    const QSize grid(std::accumulate(lay.cols.begin(), lay.cols.end(), 0) + n + 1, rows * lay.rowH + rows + 1);
    const QSize hint = t.hintPoints > 0
        ? QSize(hintWidth(look, t.hintPoints), QFontMetrics(hintFont(look)).height()).grownBy(HINT_PAD) : QSize(0, 0);
    const int edge = int(std::ceil(look.edgePx));
    if (look.shadowBlur > 0)
      lay.shadow = QMargins(look.shadowBlur, std::max(0, look.shadowBlur - look.shadowY), look.shadowBlur, look.shadowBlur + look.shadowY);
    if (look.glowRoom > 0) lay.shadow = QMargins(look.glowRoom, look.glowRoom, look.glowRoom, look.glowRoom);
    const QSize inner(std::max(grid.width(), hint.width()), grid.height() + hint.height());
    lay.box = QRect(QPoint(lay.shadow.left(), lay.shadow.top()), inner.grownBy(look.pad).grownBy(QMargins(edge, edge, edge, edge)));
    lay.table = QRect(lay.box.topLeft() + QPoint(edge + look.pad.left(), edge + look.pad.top()), grid);
    if (t.hintPoints > 0) lay.hint = QRect(QPoint(lay.table.left(), lay.table.bottom() + 1), hint);
    return lay;
  }

  qsizetype tipRowsRoom(const TipTable& t, const TipLook& look, int height) {
    const TipLayout bare = layoutTipTable(TipTable{t.head, {}, t.hintPoints}, look);   // the header and all round it
    return std::max(1, (height - bare.box.height()) / (bare.rowH + 1));
  }

  QStringList tipMoreRow(qsizetype left) { return {QStringLiteral("…"), QStringLiteral("%1 more").arg(left)}; }

  TipTable fitTipRows(TipTable t, const TipLook& look, int height) {
    const qsizetype keep = tipRowsRoom(t, look, height);
    if (t.rows.size() <= keep) return t;
    const qsizetype left = t.rows.size() - (keep - 1);
    t.rows.resize(keep - 1);
    t.rows.append(tipMoreRow(left));
    return t;
  }

  void paintTipTable(QPainter& p, const TipLayout& lay, const TipTable& t, const TipLook& look) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const qreal r = look.radius;
    // box-shadow 0 Y BLUR: rings widening out from the box, each fainter, their sum the shadow's alpha.
    for (int k = look.shadowBlur; k >= 1; --k) {
      QColor c = look.shadow;
      c.setAlphaF(float(look.shadow.alphaF() * 2.0 / (look.shadowBlur + 1) * (1.0 - double(k) / (look.shadowBlur + 1))));
      p.setBrush(c);
      p.drawRoundedRect(QRectF(lay.box.translated(0, look.shadowY)).adjusted(-k, -k, k, k), r + k, r + k);
    }
    const QRectF box(lay.box);
    if (look.edgePx > 0) {
      QPainterPath outer, inner;
      outer.addRoundedRect(box, r, r);
      const qreal e = look.edgePx;
      inner.addRoundedRect(box.adjusted(e, e, -e, -e), std::max<qreal>(0, r - e), std::max<qreal>(0, r - e));
      p.fillPath(outer.subtracted(inner), look.edge);
      p.fillPath(inner, look.box);
    } else {
      QPainterPath ground;
      ground.addRoundedRect(box, r, r);
      p.fillPath(ground, look.box);
    }
    // The grid is the table's ground showing between its cells: border-collapse, every line 1px.
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(lay.table, look.grid);
    const QFont plain = look.font, strong = bold(look.font);
    const auto row = [&](int at, const QStringList& cells, bool head) {
      for (int c = 0; c < lay.cols.size(); ++c) {
        const QRect cell = lay.cell(at, c);
        p.fillRect(cell, head ? look.th : look.td);
        p.setFont(head || c == 0 ? strong : plain);
        p.setPen(head ? look.thInk : look.tdInk);
        if (c < cells.size()) p.drawText(cell.adjusted(CELL_PAD_X, 0, -CELL_PAD_X, 0), Qt::AlignLeft | Qt::AlignVCenter, cells[c]);
      }
    };
    row(0, t.head, true);
    for (int i = 0; i < t.rows.size(); ++i) row(i + 1, t.rows[i], false);
    if (t.hintPoints > 0) {
      const HintWords h = hintWords(t.hintPoints);
      const QFont f = hintFont(look), fbold = bold(f);
      const QRect at = lay.hint.marginsRemoved(HINT_PAD);
      const int base = at.top() + QFontMetrics(f).ascent();
      int x = at.left();
      p.setPen(look.muted);
      for (const auto& [word, font] : {std::pair{h.lead, f}, std::pair{h.key, fbold}, std::pair{h.tail, f}}) {
        p.setFont(font);
        p.drawText(QPoint(x, base), word);
        x += QFontMetrics(font).horizontalAdvance(word);
      }
    }
    p.restore();
  }

}  // namespace stencil::gui
