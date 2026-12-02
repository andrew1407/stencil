#include "pageFitIcons.hpp"
#include "pageFitPainters.hpp"
#include "SearchCombo.hpp"
#include "motionPrefs.hpp"

#include <QListView>
#include <QStyleOptionComboBox>
#include <QStylePainter>
#include <algorithm>
#include <iterator>
#include <string_view>

namespace stencil::support {

  namespace {
    using Painter = void (*)(QPainter&, const QString& key, double t);

    // A key's hover length (ms, before MOTION_ICON_SPEEDUP, as the motion glyphs') and its drawing.
    struct GlyphRow {
      std::string_view key;
      double ms;
      Painter paint;
    };
    constexpr double DRAW_MS = 267, ARROW_MS = 450, SHAKE_MS = 600;
    constexpr double CENTER_MS = SHAKE_MS * 1.5, TRAVEL_MS = 675;   // the anchors play 1.5× slower
    constexpr GlyphRow ROWS[] = {
        {"crop", DRAW_MS, [](QPainter& p, const QString&, double t) { pfpaint::paintCrop(p, t); }},
        {"fitPortrait", ARROW_MS, [](QPainter& p, const QString&, double t) { pfpaint::paintFit(p, pfpaint::PORTRAIT, t); }},
        {"fitLandscape", ARROW_MS, [](QPainter& p, const QString&, double t) { pfpaint::paintFit(p, pfpaint::LANDSCAPE, t); }},
        {"placePortrait", SHAKE_MS, [](QPainter& p, const QString&, double t) { pfpaint::paintPlace(p, pfpaint::PORTRAIT, t); }},
        {"placeLandscape", SHAKE_MS, [](QPainter& p, const QString&, double t) { pfpaint::paintPlace(p, pfpaint::LANDSCAPE, t); }},
        {"center", CENTER_MS, pfpaint::paintAnchor},
    };
    // Every other key is an anchor travelling in from the centre.
    constexpr GlyphRow ANCHOR_ROW{"", TRAVEL_MS, pfpaint::paintAnchor};

    const GlyphRow& rowFor(const QString& key) {
      const auto* hit = std::find_if(std::begin(ROWS), std::end(ROWS), [&key](const GlyphRow& row) {
        return key == QLatin1String(row.key.data(), static_cast<int>(row.key.size()));
      });
      return hit == std::end(ROWS) ? ANCHOR_ROW : *hit;
    }

    // The browser trigger's glyph and mode name while the combo has its width; squeezed by a narrow window, the
    // glyph alone, centred before the arrow (the style's label box then dropped it: an empty face, user report).
    class GlyphOnlyFace : public QObject {
     public:
      GlyphOnlyFace(QComboBox* combo, int full) : QObject(combo), combo(combo), full(full) { this->combo->installEventFilter(this); }

     protected:
      bool eventFilter(QObject* watched, QEvent* e) override {
        if (watched != combo || e->type() != QEvent::Paint || combo->width() >= full) return QObject::eventFilter(watched, e);
        QStylePainter painter(combo);
        QStyleOptionComboBox opt;
        opt.initFrom(combo);
        opt.frame = true;
        opt.currentIcon = combo->itemIcon(combo->currentIndex());
        opt.iconSize = combo->iconSize();
        painter.drawComplexControl(QStyle::CC_ComboBox, opt);
        const QRect arrow = combo->style()->subControlRect(QStyle::CC_ComboBox, &opt, QStyle::SC_ComboBoxArrow, combo);
        const int right = arrow.isValid() && arrow.left() > 0 ? arrow.left() : combo->width();
        const QSize g = combo->iconSize();
        const QPoint at(std::max(2, (right - g.width()) / 2 + 2), (combo->height() - g.height()) / 2);
        painter.drawPixmap(at, opt.currentIcon.pixmap(g, combo->devicePixelRatioF()));
        return true;
      }

     private:
      QComboBox* combo;
      int full;   // the width the glyph and the longest name take
    };
  }  // namespace

  constexpr int ROW_PX = 20;

  double pageFitIconMs(const QString& key) { return rowFor(key).ms / MOTION_ICON_SPEEDUP; }

  void paintPageFitIcon(QPainter& p, const QRectF& box, const QString& key, const QColor& colour, double ms) {
    const double t = std::clamp(ms / pageFitIconMs(key), 0.0, 1.0);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(box.topLeft());
    p.scale(box.width() / 16.0, box.width() / 16.0);
    // A row's 20px glyph is drawn finer (browser .accent-dd-opt .pf-icon stroke-width 1.2).
    p.setPen(QPen(colour, box.width() == ROW_PX ? 1.2 : 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    rowFor(key).paint(p, key, t);
    p.restore();
  }

  QIcon pageFitIconFrame(const QString& key, const QColor& colour, double ms, int px, double dpr) {
    const int side = static_cast<int>(px * dpr);
    QPixmap pm(side, side);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintPageFitIcon(p, QRectF(0, 0, px, px), key, colour, motionReduced() ? 1e9 : ms);
    p.end();
    return QIcon(pm);
  }

  const GlyphSet& pageFitGlyphs() {
    static const GlyphSet set{pageFitIconFrame, pageFitIconMs, static_cast<int>(std::max(DRAW_MS, CENTER_MS) / MOTION_ICON_SPEEDUP),
                                  ROW_PX};
    return set;
  }

  void installPageFitGlyphs(gui::SearchComboBox* combo) {
    constexpr int FACE_PX = 21;   // the face glyph 1.3× the rows' 16, as the browser trigger's
    const QColor ink = combo->palette().color(QPalette::Text);
    for (int i = 0; i < combo->count(); ++i)
      combo->setItemIcon(i, pageFitIconFrame(combo->itemData(i).toString(), ink, 1e9, FACE_PX));
    combo->setIconSize(QSize(FACE_PX, FACE_PX));
    combo->setListDelegate(new MotionIconDelegate(combo->popupList(), combo, pageFitGlyphs()));
    new MotionIconFace(combo, pageFitGlyphs(), FACE_PX);
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(0);
    const int glyphOnly = combo->sizeHint().width() + combo->iconSize().width();
    combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    combo->setSizePolicy(QSizePolicy::Preferred, combo->sizePolicy().verticalPolicy());
    combo->setMinimumWidth(glyphOnly);
    new GlyphOnlyFace(combo, combo->sizeHint().width());   // the browser's select: as wide as its longest mode
  }

}  // namespace stencil::support
