#include "projectsRowChrome.hpp"

#include "iconSet.hpp"
#include "../../../support/skinPrefs.hpp"
#include "../../../support/retrowave/glow.hpp"
#include "../../../support/retrowave/tokens.hpp"
#include "../../../support/skin/SkinLookStrategy.hpp"

#include <QFontMetrics>
#include <QLinearGradient>
#include <QPainter>
#include <QPalette>
#include <algorithm>

// The project row's painted furniture (row/ProjectRowDelegateRow.cpp paints the row with it): its border,
// its origin line and its "…" chip.

namespace stencil::gui {

  namespace {
    // Browser webcore/chat.css: a badge is a sunken well, the "…" a raised button.
    void bevelBox(QPainter* p, const QRect& r, bool raised) {
      const support::SkinBevel b = support::skinBevel();
      p->fillRect(r, b.face);
      const QColor lt = raised ? b.hilight : b.shadow, rb = raised ? b.dark : b.hilight;
      p->fillRect(QRect(r.left(), r.top(), r.width(), 1), lt);
      p->fillRect(QRect(r.left(), r.top(), 1, r.height()), lt);
      p->fillRect(QRect(r.left(), r.bottom(), r.width(), 1), rb);
      p->fillRect(QRect(r.right(), r.top(), 1, r.height()), rb);
    }
  }  // namespace

  // The "…": webcore's raised button, aqua's glass tile (7px, ink dots), retrowave's neon tile, a skin's key, else the accent chip.
  void paintProjectKebab(QPainter* p, const QRect& chip, bool onKebab, bool skin, const QColor& accent,
                         const QColor& text) {
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(Qt::NoPen);
    if (skin) {
      bevelBox(p, chip, !onKebab);
      p->setBrush(text);
    } else if (support::skinTraits().hasGlassChrome) {
      const support::SkinGlass& g = support::skinGlass();
      QLinearGradient fill(chip.topLeft(), chip.bottomLeft());
      fill.setStops(g.glassStops);
      p->setPen(QPen(g.edge, 1));
      p->setBrush(fill);
      p->drawRoundedRect(QRectF(chip).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
      p->setPen(Qt::NoPen);
      p->setBrush(g.ink);
    } else if (support::skinTraits().hasNeonTiles) {   // tiles.css: a dark tile in a neon tube, its dots lit in the same light
      const support::RetrowaveTokens& t = support::retrowaveTokensNow();
      p->setBrush(onKebab ? support::rwMix(t.a, 0.18, t.tile) : t.tile);
      p->setPen(QPen(t.a, 1.5));
      p->drawRoundedRect(QRectF(chip).adjusted(0.75, 0.75, -0.75, -0.75), 8, 8);
      p->setPen(Qt::NoPen);
      p->setBrush(t.a);
    } else if (const QColor dots = support::skinLook().paintRowKey(*p, QRectF(chip), onKebab); dots.isValid()) {
      p->setPen(Qt::NoPen);   // creed's and destiny's key, as their buttons (tiles.css)
      p->setBrush(dots);
    } else {
      p->setBrush(onKebab ? accent.lighter(115) : accent);
      p->drawRoundedRect(chip, 8, 8);
      p->setBrush(Qt::white);
    }
    const int cx = chip.center().x();
    const int cy = chip.center().y();
    for (int dx = -5; dx <= 5; dx += 5) p->drawEllipse(QPointF(cx + dx, cy + 2), 1.6, 1.6);
    p->restore();
  }

  // Browser .project-row borders: gold = server, bronze = .stencil file (each with a soft 1px ring),
  // the accent-2 SHADE for the project open in THIS editor, neutral hairline otherwise.
  void paintRowBorder(QPainter* p, const QRect& rect, const QPalette& pal, const RowLook& look) {
    QColor edge;
    QColor ring;
    if (look.remote) { edge = GOLD_EDGE; ring = edge; ring.setAlpha(140); }
    else if (look.fileOrigin) { edge = BRONZE_EDGE; ring = edge; ring.setAlpha(140); }
    else if (look.current) { edge = pal.color(QPalette::Link); }
    else { edge = pal.color(QPalette::Dark); }
    p->save();
    if (look.skin) edge = ring = QColor();   // the skin's row is a plain white strip
    const bool plain = !look.remote && !look.fileOrigin && look.paired.isEmpty();
    const RowEdge skinned = paintSkinRowEdge(*p, rect, {edge, ring, 1}, look.current, plain, look.accent);
    edge = skinned.edge;
    ring = skinned.ring;
    const qreal edgeWidth = skinned.width;
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setBrush(Qt::NoBrush);
    // A paired host's: two thin gold lines a pixel apart (browser .project-paired), a server's one and a glow.
    const bool twoLines = ring.isValid() && !look.paired.isEmpty();
    if (edge.isValid()) {   // DASHED, as the browser's .project-temp
      p->setPen(QPen(edge, edgeWidth, look.temp ? Qt::DashLine : Qt::SolidLine));
      const qreal in = twoLines ? 2.5 : 1.5;
      p->drawRoundedRect(QRectF(rect).adjusted(in, in, -in, -in), twoLines ? 7 : 8, twoLines ? 7 : 8);
    }
    if (twoLines) {
      p->setPen(QPen(GOLD_EDGE, 1));
      p->drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), 9, 9);
    } else if (ring.isValid()) {
      p->setPen(QPen(ring, edgeWidth > 1 ? 3 : 1));
      p->drawRoundedRect(QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5), 9, 9);
    }
    p->restore();
  }

  // Origin line: server (gold) / .stencil (bronze) / computer (grey), plus the accent "(Current)", along
  // `line` (its left, top and width); `def` is the row's ink.
  void paintRowOrigin(QPainter* p, const RowLook& look, const QString& server, const QFont& metaF, const QRect& line,
                      const QColor& def) {
    const bool remote = look.remote, fileOrigin = look.fileOrigin, current = look.current, skin = look.skin;
    const QString& paired = look.paired;
    const QFontMetrics mfm(metaF);
    const int colLeft = line.left(), y = line.top(), colWidth = line.width();
    const QString gname = !paired.isEmpty() ? QStringLiteral("peers") : remote ? QStringLiteral("server")
                                 : (fileOrigin ? QStringLiteral("file-text")
                                               : QStringLiteral("monitor"));
    const QColor gcol = skin ? def : remote ? GOLD_EDGE : (fileOrigin ? BRONZE_EDGE : GREY_ORIGIN);
    const QString gtext = !paired.isEmpty() ? paired : remote ? server
                                 : (fileOrigin ? QStringLiteral(".stencil")
                                               : QStringLiteral("computer"));
    if (!hasIcon(gname)) return;
    const int gs = 13;
    if (skin) {
      const int bw = gs + 4 + std::min(mfm.horizontalAdvance(gtext), colWidth - (gs + 4)) + 4;
      bevelBox(p, QRect(colLeft - 2, y - 1, bw, mfm.height() + 2), false);
    }
    p->setRenderHint(QPainter::Antialiasing, true);
    themedIcon(gname, gcol, gs).paint(
        p, QRect(colLeft, y + (mfm.height() - gs) / 2, gs, gs));
    p->setFont(metaF);
    p->setPen(gcol);
    int tx = colLeft + gs + 4;
    const int gw = std::min(mfm.horizontalAdvance(gtext), colWidth - (gs + 4));
    // Only a server ADDRESS is ellipsised; the other two are short words that always fit.
    p->drawText(QRect(tx, y, gw, mfm.height()),
                Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                remote ? mfm.elidedText(gtext, Qt::ElideRight, gw) : gtext);
    tx += gw;
    if (current && skin) {
      QFont bold(metaF);
      bold.setBold(true);
      const QFontMetrics bfm(bold);
      const QString cur = QStringLiteral("(Current)");
      const QRect badge(tx + 8, y - 1, bfm.horizontalAdvance(cur) + 6, mfm.height() + 2);
      bevelBox(p, badge, false);
      p->setFont(bold);
      p->setPen(def);
      p->drawText(badge, Qt::AlignCenter | Qt::TextSingleLine, cur);
    } else if (current) {
      p->setPen(look.accent);
      p->drawText(QRect(tx, y, colWidth - (tx - colLeft), mfm.height()),
                  Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                  QStringLiteral(" (Current)"));
    }
  }

}  // namespace stencil::gui
