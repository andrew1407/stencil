#include "lift.hpp"

#include "inks.hpp"
#include "../cssShadow/box.hpp"
#include "../focusRing/rings.hpp"
#include "../motionPrefs.hpp"
#include "../uiTimings.hpp"
#include "../vsync/FramePulse.hpp"

#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadioButton>
#include <QToolButton>
#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double EASE_MS = 160;      // tiles.css: transform .16s ease-out, box-shadow .16s ease-out
    constexpr double GROW = 0.1;         // scale(1.1) under the pointer
    constexpr double CHOSEN_GROW = 0.05; // scale(1.05) chosen
    constexpr int SMALL_TILE_PX = 44;    // a 34px toolbar tile, its padding and the window's dpi slack
    constexpr int REACH_PX = 48;         // 1.5 x the 18px blur, its 8px drop and 4px spread, grown 1.1x
    bool& grabFlag() { static bool on = false; return on; }

    // A spread with no blur: a solid band `px` wide round the box.
    void spreadBand(QPainter& p, const QRectF& box, double px, const QColor& c) {
      QPainterPath band;
      band.setFillRule(Qt::OddEvenFill), band.addRect(box.adjusted(-px, -px, px, px)), band.addRect(box), p.fillPath(band, c);
    }
    QColor alphaOf(QColor c, double k) { return QColor(c.red(), c.green(), c.blue(), int(std::lround(c.alpha() * k))); }

    // An overflowing list (a scroll area's viewport) cuts what lies past it, as overflow: auto does.
    QRect clipOf(const QWidget* w, const QWidget* window) {
      QRect r = window->rect();
      for (const QWidget* p = w->parentWidget(); p && p != window; p = p->parentWidget())
        if (p->objectName() == QLatin1String("qt_scrollarea_viewport")) r &= QRect(p->mapTo(window, QPoint(0, 0)), p->size());
      return r;
    }
  }  // namespace

  FeelStencilLift::FeelStencilLift(QWidget* window) : QWidget(window) {
    setAttribute(Qt::WA_TransparentForMouseEvents), setAttribute(Qt::WA_NoSystemBackground), setFocusPolicy(Qt::NoFocus);
    setGeometry(window->rect());
    ticker = new FrameTicker(this, [this] { step(); });
    show(), raise();
  }

  bool FeelStencilLift::grabbing() { return grabFlag(); }
  bool FeelStencilLift::isTile(const QWidget* w) { return w && w->isEnabled() && w->isVisible() && isTileFace(w); }

  bool FeelStencilLift::isTileFace(const QWidget* w) {
    if (w->isWindow()) return false;
    if (const auto* c = qobject_cast<const QComboBox*>(w)) return !c->isEditable();
    const auto* b = qobject_cast<const QAbstractButton*>(w);
    if (!b || b->property("kwChipX").toBool() || b->property("swatchColor").isValid()) return false;
    if ((qobject_cast<const QCheckBox*>(b) || qobject_cast<const QRadioButton*>(b)) && b->objectName() != QLatin1String("formulaPill"))
      return false;
    if (b->property("logoMark").toBool()) return false;
    for (const char* bare : {"chatCardMore", "modalClosePill", "biPresetWhite", "biPresetBlack"})
      if (b->objectName() == QLatin1String(bare)) return false;
    for (const QWidget* p = b->parentWidget(); p; p = p->parentWidget())
      if (qobject_cast<const QMenu*>(p) || p->objectName() == QLatin1String("accentPopover")) return false;
    return true;
  }

  bool FeelStencilLift::isChosen(const QWidget* w) {
    const auto* b = qobject_cast<const QAbstractButton*>(w);
    return b && ((b->isCheckable() && b->isChecked()) || b->property("primaryCta").toBool() ||
                 b->property("drawToggle").toString() == QLatin1String("on") || b->property("placementActive").toBool());
  }

  bool FeelStencilLift::isSmallTile(const QWidget* w) {
    const auto* b = qobject_cast<const QToolButton*>(w);
    return b && b->toolButtonStyle() == Qt::ToolButtonIconOnly && b->width() <= SMALL_TILE_PX && std::abs(b->width() - b->height()) <= 4;
  }

  void FeelStencilLift::setHot(QWidget* tile) {
    if (hotTile == tile) return;
    if (hotTile) dirty(hotTile);
    hotTile = tile;
    if (tile) { adopt(tile); dirty(tile); }
    raise(), ticker->start();
  }

  void FeelStencilLift::setRing(QWidget* w) {
    if (ringed == w) return;
    if (ringed) dirty(ringed);
    ringed = w;
    if (w) { dirty(w); raise(); }
  }

  void FeelStencilLift::tileChanged(QWidget* tile) {
    if (grabbing()) return;
    if (!lifts.contains(tile) && isChosen(tile) && isTile(tile) && isOnTop(tile)) {   // newly chosen, whatever this layer still owes
      adopt(tile), ticker->start(), dirty(tile);
      QMetaObject::invokeMethod(this, &QWidget::raise, Qt::QueuedConnection);
      return;
    }
    if (pending || (tile != hotTile && tile != ringed && !lifts.contains(tile))) return;
    // This layer repaints over the tile in the tile's own pass; only a grown face's rim past the tile is left to follow.
    const QRect home(tile->mapTo(window(), QPoint(0, 0)), tile->size());
    const QRegion rim = QRegion(reach(tile).adjusted(REACH_PX, REACH_PX, -REACH_PX, -REACH_PX)) - home;
    if (!rim.isEmpty()) pending = true, update(rim);
  }

  void FeelStencilLift::adopt(QWidget* tile) {
    if (lifts.contains(tile)) return;
    const double from = motionReduced() ? 1.0 : 0.0;
    lifts.insert(tile, Lift{{isChosen(tile) ? from : 0.0, true}, {tile == hotTile ? from : 0.0, true}});
    connect(tile, &QObject::destroyed, this, &FeelStencilLift::forget, Qt::UniqueConnection);
  }

  void FeelStencilLift::forget(QObject* tile) { lifts.remove(static_cast<QWidget*>(tile)); }

  double FeelStencilLift::liftOf(const QWidget* tile) const {
    const auto it = lifts.constFind(const_cast<QWidget*>(tile));
    return it == lifts.cend() ? 0 : std::max(it->frame.shown(), it->hover.shown());
  }
  double FeelStencilLift::hoverOf(const QWidget* tile) const {
    const auto it = lifts.constFind(const_cast<QWidget*>(tile));
    return it == lifts.cend() ? 0 : it->hover.shown();
  }

  QRect FeelStencilLift::reach(const QWidget* tile) const {
    const QRect r(tile->mapTo(window(), QPoint(0, 0)), tile->size());
    const int grow = int(std::ceil(std::max(r.width(), r.height()) * GROW / 2));
    return r.adjusted(-grow - REACH_PX, -grow - REACH_PX, grow + REACH_PX, grow + REACH_PX);
  }

  void FeelStencilLift::dirty(const QWidget* w) { pending = true, update(reach(w)); }

  // Under a window's own overlay (a modal's scrim, a panel over it) a tile is hidden, its lift too.
  bool FeelStencilLift::isOnTop(const QWidget* w) const {
    const QWidget* top = window()->childAt(w->mapTo(window(), w->rect().center()));
    return top && (top == w || w->isAncestorOf(top)) && !w->visibleRegion().isEmpty();
  }

  // A tile's frame runs toward 1 while chosen, its hover while hot, each EASE_MS end to end; both settled at 0, it drops out.
  void FeelStencilLift::step() {
    const qint64 now = FramePulse::now();
    const double dt = lastMs < 0 || motionReduced() ? EASE_MS : double(now - lastMs);
    lastMs = now;
    bool moving = false;
    for (auto it = lifts.begin(); it != lifts.end();) {
      QWidget* tile = it.key();
      const bool alive = tile->isVisible() && isTile(tile);
      const bool framed = alive && isChosen(tile) && isOnTop(tile), hot = alive && tile == hotTile;
      Lift& l = it.value();
      const bool frameMoved = l.frame.advance(framed, dt, EASE_MS), hoverMoved = l.hover.advance(hot, dt, EASE_MS);
      if (alive && (frameMoved || hoverMoved)) { moving = true; dirty(tile); }
      if (!alive || (!framed && !hot && l.frame.progress == 0 && l.hover.progress == 0)) { it = lifts.erase(it); continue; }
      ++it;
    }
    if (!moving) { ticker->stop(); lastMs = -1; }
  }

  // --fl-hover then --fl-chosen, eased in from none as CSS does (offsets, blur, spread and alpha times k), under the grow.
  void FeelStencilLift::paintTile(QPainter& p, QWidget* tile, double frame, double hover) const {
    const FlTokens& t = feelStencilTokensNow();
    const QRectF home(tile->mapTo(window(), QPoint(0, 0)), tile->size());
    const qreal s = isSmallTile(tile) && !motionReduced() ? 1 + std::max(GROW * hover, CHOSEN_GROW * frame) : 1;
    p.save();
    p.setClipRect(clipOf(tile, window()));
    p.setTransform(QTransform::fromTranslate(home.center().x(), home.center().y()).scale(s, s).translate(-home.center().x(), -home.center().y()), true);
    if (t.dark) {   // hover 0 8px 18px 4px rgba(0,0,0,.7); chosen 0 0 0 3px rgba(245,245,245,.95), 0 0 14px 4px rgba(0,0,0,.85)
      if (hover > 0) paintCssShadow(p, home, {QPointF(0, 8 * hover), 18 * hover, 4 * hover, QColor(0, 0, 0, int(std::lround(178.5 * hover)))});
      if (frame > 0) {
        paintCssShadow(p, home, {QPointF(), 14 * frame, 4 * frame, QColor(0, 0, 0, int(std::lround(216.75 * frame)))});
        spreadBand(p, home, 3 * frame, alphaOf(QColor(245, 245, 245, 242), frame));
      }
    } else {        // hover 0 8px 18px 2px rgba(0,0,0,.42); chosen 0 0 0 3px #fff, 0 0 0 4px rgba(0,0,0,.3), 0 0 12px 4px rgba(0,0,0,.38)
      if (hover > 0) paintCssShadow(p, home, {QPointF(0, 8 * hover), 18 * hover, 2 * hover, QColor(0, 0, 0, int(std::lround(107.1 * hover)))});
      if (frame > 0) {
        paintCssShadow(p, home, {QPointF(), 12 * frame, 4 * frame, QColor(0, 0, 0, int(std::lround(96.9 * frame)))});
        spreadBand(p, home, 4 * frame, alphaOf(QColor(0, 0, 0, 77), frame));
        spreadBand(p, home, 3 * frame, alphaOf(Qt::white, frame));
      }
    }
    grabFlag() = true;
    const QPixmap face = tile->grab();
    grabFlag() = false;
    p.drawPixmap(home, face, QRectF(face.rect()));
    p.restore();
  }

  // :focus-visible: outline 2px solid --fl-tile-hot, offset 2px, square, scaled with a lifted tile; a focused field wears
  // none, only box-shadow 0 0 0 1px --fl-tile-base flush round its border (tiles.css).
  void FeelStencilLift::paintRing(QPainter& p) const {
    if (!ringed || !ringed->isVisible() || ringed->window() != window()) return;
    const QRectF box(ringed->mapTo(window(), QPoint(0, 0)), ringed->size());
    const qreal s = isSmallTile(ringed) && !motionReduced() ? 1 + GROW * hoverOf(ringed) : 1;
    p.save();
    p.setClipRect(clipOf(ringed, window()));
    p.setTransform(QTransform::fromTranslate(box.center().x(), box.center().y()).scale(s, s).translate(-box.center().x(), -box.center().y()), true);
    const FlTokens& t = feelStencilTokensNow();
    if (isTextField(ringed)) spreadBand(p, box, 1, t.tileBase); else spreadBand(p, box.adjusted(-2, -2, 2, 2), 2, t.tileHot);
    p.restore();
  }

  void FeelStencilLift::paintEvent(QPaintEvent* e) {
    pending = false;
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    // Only the lifts the repaint reaches: any repaint under the window-wide overlay ran every lift's blur and grab.
    const QRegion asked = e->region();
    for (auto it = lifts.cbegin(); it != lifts.cend(); ++it) {
      const double frame = it->frame.shown(), hover = it->hover.shown();
      if (frame + hover > 0 && it.key()->isVisible() && asked.intersects(reach(it.key())) && isOnTop(it.key()))
        paintTile(p, it.key(), frame, hover);
    }
    paintRing(p);
  }

}  // namespace stencil::support
