#include "frames.hpp"
#include "../skin/framedLook.hpp"

#include "litGlyphs.hpp"

#include "sky.hpp"
#include "../motionPrefs.hpp"
#include "../skin/skinFont.hpp"
#include "../skin/skinMetrics.hpp"
#include "../skin/widgetKind.hpp"
#include "../vsync/FramePulse.hpp"

#include <QApplication>
#include <QHash>
#include <QMainWindow>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolBar>
#include <QPushButton>
#include <QToolButton>

#include <algorithm>
#include <utility>

namespace stencil::support {

  namespace {
    constexpr int RINGS_KEPT = 32;   // the toolbar's lens sizes x its four states x the screens' ratios

    // qss/creed/tiles.qss: every main-toolbar button but the two worded keycaps and the colour swatches is a round lens.
    bool isLens(const QWidget* w) {
      if (!qobject_cast<const QToolButton*>(w) || isNamed(w, {"drawFaceBtn", "openImageBtn"}) || w->property("colorSwatch").toBool())
        return false;
      for (const QWidget* up = w->parentWidget(); up && !up->isWindow(); up = up->parentWidget())
        if (qobject_cast<const QToolBar*>(up)) return up->objectName() == QLatin1String("mainToolbar");
      return false;
    }
    // tiles.css #controls-body .btn-icon's 2px ring: cream at rest, white-gold hovered, the hot rim chosen, faint dead.
    QColor ringInk(const QToolButton* b, const CreedTokens& t) {
      if (!b->isEnabled()) return QColor(204, 218, 216, 56);
      if (b->isChecked()) return t.rimHot;
      return b->underMouse() ? QColor(0xff, 0xf6, 0xd2) : QColor(240, 232, 192, 224);
    }
    // One stroke of the ring as a sprite (drawn edge by edge, a translucent border overlaps darker at its joins), keyed
    // without a string: every lens repaints under the moving sky each frame.
    const QPixmap& ringSprite(QSize size, qreal dpr, const QColor& ink) {
      using Key = std::pair<std::pair<int, int>, std::pair<qreal, QRgb>>;
      static QHash<Key, QPixmap> rings;
      const Key key{{size.width(), size.height()}, {dpr, ink.rgba()}};
      if (const auto hit = rings.constFind(key); hit != rings.constEnd()) return hit.value();
      if (rings.size() >= RINGS_KEPT) rings.clear();
      QPixmap pm(size * dpr);
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(QPen(ink, 2));
      const qreal r = std::min<qreal>(19, std::min(size.width(), size.height()) / 2.0) - 1;
      p.drawRoundedRect(QRectF(QPointF(0, 0), size).adjusted(1, 1, -1, -1), r, r);
      p.end();
      return rings.insert(key, pm).value();
    }
    // The look a kept sea was painted in: the colours paintCreedSky reads.
    quint64 skyKey(const CreedTokens& t) {
      quint64 k = 0;
      for (const QColor& c : {t.abyss, t.deep, t.sea, t.seaHi, t.mote, t.moteNear, t.moteFar}) k = k * 1000003u ^ c.rgba();
      return k;
    }
    constexpr char CAPS[] = "crCaps";   // set where the skin put a title in spaced capitals, to give its case back
    constexpr int CAPS_SPACING_PCT = 118;
    constexpr qint64 MIN_FRAME_MS = 30;   // the sea's full repaint at most ~33 times a second

    // A round key takes no straight bevel: its dark foot line cut across the ring (user report).
    bool isRoundKey(const QWidget* w) {
      if (w->property("chatAction").toBool() || isNamed(w, {"panelCollapseBtn", "panelReopenBtn", "pointDelBtn"})) return true;
      for (const QWidget* up = w->parentWidget(); up && !up->isWindow(); up = up->parentWidget())
        if (isNamed(up, {"chatTitleBar"})) return true;   // panel.css .chat-hbtn, round in the dock's sheet
      return false;
    }
    // ground.css: dark glass in a thin gold frame, a faint black ring inside it, 2px corners.
    void paintGlass(QPainter& p, const QRect& box, const CreedTokens& t) {
      if (box.width() < 3 || box.height() < 3) return;
      p.setRenderHint(QPainter::Antialiasing);
      QPainterPath body;
      body.addRoundedRect(QRectF(box).adjusted(0.5, 0.5, -0.5, -0.5), 2, 2);
      p.fillPath(body, t.glass);
      p.setBrush(Qt::NoBrush);
      p.setPen(QPen(QColor(0, 0, 0, 46), 1));
      p.drawRoundedRect(QRectF(box).adjusted(1.5, 1.5, -1.5, -1.5), 1, 1);
      p.setPen(QPen(t.frame, 1));
      p.drawPath(body);
    }
  }  // namespace

  CreedFrames::CreedFrames(QObject* parent)
      : QObject(parent), grounds(this, {[this] { return isBeatDue(); },
                                        [](QWidget* g) { return isSkyShell(g) ? shellGaps(g, g->rect()) : QRegion(g->rect()); }}) {}

  CreedFrames::~CreedFrames() {
    sky.settle();
    releaseCreedSea();
    dropCapsTitles(CAPS, CAPS_SPACING_PCT);
  }

  bool CreedFrames::eventFilter(QObject* o, QEvent* e) {
    if (!o->isWidgetType() || inside.contains(o)) return false;
    auto* w = static_cast<QWidget*>(o);
    switch (e->type()) {
      case QEvent::Paint:
        if (isGround(w) || isSkyShell(w) || isPointsPanel(w)) return paintOver(w, static_cast<QPaintEvent*>(e));
        if (isLens(w)) return paintRing(w, static_cast<QPaintEvent*>(e));
        if (auto* b = qobject_cast<QPushButton*>(w); b && paintLitButton(b)) return true;
        if (isInsetTile(w) && !isRoundKey(w) && w->isEnabled()) return paintBevel(w, static_cast<QPaintEvent*>(e));
        return false;
      case QEvent::Polish: case QEvent::Show: case QEvent::FontChange:
        if (isCapsTitle(w)) setCapsTitle(w, true, CAPS, CAPS_SPACING_PCT);
        return false;
      case QEvent::DynamicPropertyChange:
        if (isGround(w)) applySkinMetrics(w);   // fullscreen: no page gap
        return false;
      default: return false;
    }
  }

  // tokens.css --cr-bevel: inside the 2px rim a warm 1px light along the cap's top, a dark one along its foot; a dead
  // tile has none (tiles.css :disabled box-shadow none).
  bool CreedFrames::paintBevel(QWidget* w, QPaintEvent* e) {
    paintOwnFirst(inside, w, e);
    const QRectF r = QRectF(w->rect()).adjusted(2, 2, -2, -2);
    if (r.width() < 8 || r.height() < 4) return true;
    QPainter p(w);
    const qreal in = std::min<qreal>(3, r.width() / 4);   // the 5px corner's inner curve
    p.fillRect(QRectF(r.left() + in, r.top(), r.width() - 2 * in, 1), QColor(255, 244, 196, 82));
    p.fillRect(QRectF(r.left() + in, r.bottom() - 1, r.width() - 2 * in, 1), QColor(0, 0, 0, 179));
    return true;
  }

  bool CreedFrames::paintRing(QWidget* w, QPaintEvent* e) {
    paintOwnFirst(inside, w, e);
    QPainter p(w);
    p.drawPixmap(0, 0, ringSprite(w->size(), w->devicePixelRatioF(), ringInk(static_cast<QToolButton*>(w), creedTokensNow())));
    return true;
  }

  bool CreedFrames::paintOver(QWidget* w, QPaintEvent* e) {
    paintOwnFirst(inside, w, e);
    QPainter p(w);
    const CreedTokens& t = creedTokensNow();
    if (isGround(w) || isSkyShell(w)) {
      const bool still = motionReduced();
      const qint64 ms = still ? 0 : lastMs >= 0 ? lastMs : FramePulse::now();   // the beat on screen: the sea's kept frame
      sky.paintOn(p, w, skyArea(w), skyKey(t), ms, e->rect(), [&] { paintCreedSky(p, skyArea(w), e->rect(), t, ms); });
      if (isGround(w)) paintGlass(p, wrapperBox(w), t);
      if (!still) grounds.track(w);
    } else {
      paintGlass(p, frameBoxOf(w), t);
    }
    return true;
  }

  // The worker paints the next sea on the tick after a repaint, off its way, and the grounds repaint as its moment comes.
  bool CreedFrames::isBeatDue() {
    const qint64 now = FramePulse::now();
    const auto ask = [this](qint64 ms) {
      const CreedTokens t = creedTokensNow();
      sky.renderAhead(skyKey(t), ms, [t](QPainter& p, const QRect& area, qint64 at) { paintCreedSky(p, area, area, t, at); });
    };
    if (const qint64 landed = sky.takeLanded(now, now - 2 * MIN_FRAME_MS); landed >= 0) {
      lastMs = landed;
      return true;
    }
    if (lastMs >= 0 && now - lastMs < MIN_FRAME_MS) return ask(lastMs + MIN_FRAME_MS), false;
    if (!sky.hasWindow()) return lastMs = now, true;
    ask(now);
    return false;
  }

}  // namespace stencil::support
