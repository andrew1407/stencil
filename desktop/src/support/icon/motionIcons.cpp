#include "motionIcons.hpp"
#include "../look/lookDress.hpp"
#include "motionIconPainters.hpp"
#include "motionPrefs.hpp"
#include "skin/SkinLookStrategy.hpp"
#include "skinPrefs.hpp"
#include "vice/inks.hpp"

#include <QComboBox>

namespace stencil::support {

  namespace {

    // mode → its hover keyframes' length (ms, before MOTION_ICON_SPEEDUP) and its glyph.
    struct MotionIconRow {
      const char* mode;
      double ms;
      void (*paint)(QPainter&, const QColor&, double);
    };
    const MotionIconRow ROWS[] = {
        {"none", 450, mmpaint::paintNone},     {"slide", 450, mmpaint::paintSlide},   {"neon", 600, mmpaint::paintNeon},
        {"transition", 450, mmpaint::paintTransition},
        {"water", 1125, mmpaint::paintWater},  {"fire", 900, mmpaint::paintFire},
        {"particles", 825 + 4 * 90, mmpaint::paintParticles},
    };

    // An unknown mode times as a 450ms one and paints as dust.
    const MotionIconRow& rowFor(const QString& mode) {
      static const MotionIconRow fallback{"", 450, mmpaint::paintParticles};
      for (const MotionIconRow& row : ROWS)
        if (mode == QLatin1String(row.mode)) return row;
      return fallback;
    }

  }  // namespace

  double motionIconMs(const QString& mode) { return rowFor(mode).ms / MOTION_ICON_SPEEDUP; }

  // `box` is square, any size — the drawing is 16 units; a big `ms` = at rest.
  void paintMotionIcon(QPainter& p, const QRectF& box, const QString& mode,
                       const QColor& colour, double ms) {
    const double s = box.width() / 16.0;
    const double t = std::clamp(ms / motionIconMs(mode), 0.0, 1.0);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(box.topLeft());
    p.scale(s, s);
    QPen pen(colour, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    rowFor(mode).paint(p, colour, t);
    p.restore();
  }

  QIcon motionIconFrame(const QString& mode, const QColor& colour, double ms, int px, double dpr) {
    QPixmap pm(int(px * dpr), int(px * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintMotionIcon(p, QRectF(0, 0, px, px), mode, colour, ms);
    p.end();
    // `colour` is already the row's: a mode Qt generates washes a hovered row's glyph in the palette's Highlight.
    QIcon icon;
    for (const QIcon::Mode m : {QIcon::Normal, QIcon::Active, QIcon::Selected}) icon.addPixmap(pm, m);
    return icon;
  }

  QIcon motionModeIcon(const QString& mode, const QColor& colour, int px, double dpr) {
    return motionIconFrame(mode, colour, 1e9, px, dpr);
  }

  QColor glyphInk(const QWidget* w) {
    const QColor skin = skinLook().ink(SkinLookStrategy::Ink::GLYPH, skinDark());
    const QColor hot = skinLook().hotControlGlyph();
    if (hot.isValid() && qobject_cast<const QComboBox*>(w) && w->isEnabled() && w->underMouse()) return hot;
    if (const QColor key = skinLook().keyGlyph(w); key.isValid() && w->isEnabled()) return key;
    if (skin.isValid() && w && w->isEnabled()) return skin;
    if (!w) return support::lookPalette().color(QPalette::Text);
    // Never the Inactive group: a sheet's differs, and a glyph is baked, so one drawn before activation would keep it.
    return w->palette().color(w->isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::Text);
  }

  const GlyphSet& motionGlyphs() {
    static const GlyphSet set{motionIconFrame, motionIconMs, MOTION_ICON_HOVER_MS};
    return set;
  }

  MotionIconDelegate::MotionIconDelegate(QAbstractItemView* view, QObject* parent, const GlyphSet& glyphs)
      : QStyledItemDelegate(parent), view(view), glyphs(glyphs) {
    this->view->viewport()->installEventFilter(this);
    tick.setInterval(16);
    QObject::connect(&tick, &QTimer::timeout, this->view->viewport(), [this] {
      if (support::motionElapsed(clock.elapsed(), scale) > this->glyphs.hoverMs) tick.stop();
      this->view->viewport()->update();
    });
  }

  void MotionIconDelegate::paint(QPainter* p, const QStyleOptionViewItem& option,
                                 const QModelIndex& index) const {
    // The frame is handed to the style AS the row's icon, never painted beside it.
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    const QString mode = index.data(Qt::UserRole).toString();
    const bool hovered = index.row() == hoverRow;
    const double ms = hovered ? double(support::motionElapsed(clock.elapsed(), scale)) : 1e9;
    // The browser's 16px, not PM_SmallIconSize (half again as big on a Mac).
    opt.decorationSize = QSize(glyphs.rowPx, glyphs.rowPx);
    const double dpr = p->device() ? p->device()->devicePixelRatio() : 1.0;
    // The row's words' colour: HighlightedText's white vanished on the light theme's accent wash, and a skin's lit row
    // recolours its words (creed's gold), which the glyph follows (user report).
    const QColor lit = skinLook().ink(SkinLookStrategy::Ink::HOT_ROW_WORDS, skinDark());
    const bool hot = hovered || (opt.state & (QStyle::State_MouseOver | QStyle::State_Selected));
    const QColor ink = hot && lit.isValid() ? lit
                       : skinLook().ink(SkinLookStrategy::Ink::GLYPH, skinDark()).isValid() ? glyphInk(view) : opt.palette.color(QPalette::Text);
    opt.icon = glyphs.frame(mode, ink, ms, glyphs.rowPx, dpr);
    opt.features |= QStyleOptionViewItem::HasDecoration;
    const QWidget* w = opt.widget;
    QStyle* style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, p, w);
  }

  bool MotionIconDelegate::eventFilter(QObject* watched, QEvent* e) {
    if (!support::skinTraits().hasIconMotion) return QStyledItemDelegate::eventFilter(watched, e);
    if (watched == view->viewport() && (e->type() == QEvent::MouseMove || e->type() == QEvent::HoverMove)) {
      const QPoint pos = e->type() == QEvent::MouseMove ? static_cast<QMouseEvent*>(e)->pos()
                                                        : static_cast<QHoverEvent*>(e)->position().toPoint();
      const int row = view->indexAt(pos).row();
      if (row != hoverRow) { hoverRow = row; clock.restart(); scale = support::motionScale(); tick.start(); }
    } else if (watched == view->viewport() && e->type() == QEvent::Leave) {
      hoverRow = -1;
      tick.stop();
      view->viewport()->update();
    }
    return QStyledItemDelegate::eventFilter(watched, e);
  }

  MotionIconFace::MotionIconFace(QComboBox* combo, const GlyphSet& glyphs, int px)
      : QObject(combo), combo(combo), glyphs(glyphs), px(px) {
    this->combo->installEventFilter(this);
    tick.setInterval(16);
    QObject::connect(&tick, &QTimer::timeout, this->combo, [this] { frame(); });
    QObject::connect(this->combo, &QComboBox::currentIndexChanged, this->combo, [this](int) { play(); });
  }

  void MotionIconFace::play() {
    if (!support::skinTraits().hasIconMotion || !combo->isEnabled()) return;   // a greyed selector holds still
    clock.restart();
    scale = support::motionScale();
    tick.start();
    frame();
  }

  // A QIcon bakes its pixels, so a theme flip left these in the OLD ink; the popup rows
  // are painted live by MotionIconDelegate.
  void MotionIconFace::reink() {
    const QColor ink = glyphInk(combo);
    if (ink == inked) return;   // …and only when it really moved: setItemIcon repaints
    inked = ink;
    const double dpr = combo->devicePixelRatioF();
    for (int i = 0; i < combo->count(); ++i)
      combo->setItemIcon(i, glyphs.frame(combo->itemData(i).toString(), ink, 1e9, px, dpr));
  }

  bool MotionIconFace::eventFilter(QObject* watched, QEvent* e) {
    if (watched == combo) {
      if (e->type() == QEvent::Enter || e->type() == QEvent::Leave) {   // the hovered ink comes and goes with the pointer
        inked = QColor();
        reink();
        if (e->type() == QEvent::Enter) play();
      } else if (e->type() == QEvent::PaletteChange || e->type() == QEvent::StyleChange || e->type() == QEvent::EnabledChange) reink();
    }
    return QObject::eventFilter(watched, e);
  }

  void MotionIconFace::frame() {
    const int row = combo->currentIndex();
    if (row < 0) { tick.stop(); return; }
    const QString mode = combo->itemData(row).toString();
    const double ms = support::motionElapsed(clock.elapsed(), scale);
    const bool done = ms >= glyphs.ms(mode);
    const double dpr = combo->devicePixelRatioF();
    combo->setItemIcon(row, glyphs.frame(mode, glyphInk(combo), done ? 1e9 : ms, px, dpr));
    if (done) tick.stop();
  }

}  // namespace stencil::support
