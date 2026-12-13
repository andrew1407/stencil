#include "ground.hpp"
#include "glow.hpp"
#include "tabs/partLights.hpp"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QLineEdit>
#include <QMainWindow>
#include <QAbstractItemView>
#include <QLinearGradient>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QToolBar>

#include <algorithm>

namespace stencil::support {

  namespace {
    constexpr double PAD_X = 13.5;    // the box's 1.5px tube and 12px padding (.controls-wrapper padding 8px 12px)
    constexpr double PAD_Y = 9.5;     // …and its 8px top and bottom
    constexpr double PANEL_GAP = -1;  // 8px under the header's row, which its bar's even 9px padding ends past
    constexpr double PANEL_RADIUS = 5;
    constexpr int GRID_PX = 48;
  }  // namespace

  QRect seenIn(const QWidget* child, const QWidget* host) {
    QRect seen = host->rect();
    for (const QWidget* a = child->parentWidget(); a && a != host; a = a->parentWidget())
      if (a->parentWidget() && a->parentWidget()->inherits("QAbstractScrollArea"))   // a viewport: overflow clips
        seen &= QRect(a->mapTo(host, QPoint(0, 0)), a->size());
    return seen;
  }

  bool rwHasPartLights(const QWidget* w) { return dynamic_cast<const RwLitParts*>(w) != nullptr; }

  bool paintPartLights(QPainter& p, const QWidget* w, const QPoint& at, const RetrowaveTokens& t) {
    const auto* parts = dynamic_cast<const RwLitParts*>(w);
    if (!parts) return false;
    const double k = t.glowBase;
    for (const RwPartLight& l : parts->rwPartLights()) {
      const QRect box = l.box.translated(at);
      if (!l.open) {   // a hovered part's light at full strength under the fade: one kept light, not one per eased step
        const qreal was = p.opacity();
        p.setOpacity(was * l.hover);
        paintShadows(p, box, 10, {{12 * k, rwAlpha(t.a, 0.6)}});
        p.setOpacity(was);
        continue;
      }
      paintShadows(p, box, 10, {{12 * k, rwAlpha(t.a, 0.75)}, {28 * k, rwAlpha(t.a, 0.3)}});
      p.setBrush(Qt::NoBrush);
      p.setPen(QPen(rwAlpha(t.core, 0.6), 0.5));
      p.drawRoundedRect(QRectF(box).adjusted(-0.25, -0.25, 0.25, 0.25), 10.25, 10.25);
    }
    return true;
  }

  void rwStrokeTube(QPainter& p, const QRect& r, const RwFace& f) {
    QPainterPath tube;
    tube.addRoundedRect(QRectF(r).adjusted(0.75, 0.75, -0.75, -0.75), f.radius, f.radius);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(f.border, 1.5));
    p.drawPath(tube);
    if (!f.topBorder.isValid()) return;
    p.save();
    p.setClipRect(QRectF(r.x(), r.y(), r.width(), f.radius));
    p.setPen(QPen(f.topBorder, 1.5));
    p.drawPath(tube);
    p.restore();
  }

  // glow.css's lit row: a menu's active row or a selector list's current one, its inset haze inside the sheet's ring.
  bool rwIsRowList(const QWidget* w) {
    const auto* view = w && w->parentWidget() ? qobject_cast<const QAbstractItemView*>(w->parentWidget()) : nullptr;
    return view && view->viewport() == w && view->objectName() == QLatin1String("searchComboList");
  }

  void paintRowLight(QPainter& p, const QWidget* w, const RetrowaveTokens& t) {
    QRect row;
    if (const auto* menu = qobject_cast<const QMenu*>(w); menu && menu->activeAction() && menu->activeAction()->isEnabled())
      row = menu->actionGeometry(menu->activeAction());
    else if (rwIsRowList(w)) {
      const auto* view = static_cast<const QAbstractItemView*>(w->parentWidget());
      if (view->currentIndex().isValid()) row = view->visualRect(view->currentIndex());
    }
    if (row.width() < 4 || row.height() < 4) return;
    paintShadows(p, row, 6, {{12, t.haze, true}});
  }

  // windows.css's message bubbles: the neon round the user's and the assistant's, red round a failed turn; a
  // glow alone, the bubble's own sheet its edge. False for anything else.
  bool paintCardGlow(QPainter& p, const QWidget* w, const QRect& box, const RetrowaveTokens& t) {
    if (!w->objectName().startsWith(QLatin1String("chatCard")) || w->objectName() == QLatin1String("chatCardMuted")) return false;
    const QColor c = w->objectName() == QLatin1String("chatCardError") ? t.danger : t.a;
    paintShadows(p, box, 10, {{10 * t.glowBase, rwAlpha(c, 0.45)}});
    return true;
  }

  // windows.css .console-body: a CRT well, faint scanlines every 3px under an inset glow of the neon.
  void paintCrt(QPainter& p, const QWidget* w, const RetrowaveTokens& t) {
    if (w->objectName() != QLatin1String("consoleBox")) return;
    const QColor line = rwAlpha(t.a, 0.07);
    for (int y = 2; y < w->height(); y += 3) p.fillRect(QRect(0, y, w->width(), 1), line);
    paintShadows(p, w->rect(), 0, {{28 * t.glowBase, rwAlpha(t.a, 0.22), true}});
  }

  void paintWrapper(QPainter& p, const QWidget* ground, const RetrowaveTokens& t, const std::function<double(const QWidget*)>& onOf) {
    const WrapperParts parts = wrapperParts(ground);
    const QRect box = wrapperBoxOf(parts);
    if (box.isEmpty()) return;
    RwState lit;
    for (const QToolBar* bar : {parts.header, parts.controls})
      if (bar) lit.on *= onOf(bar);
    const RwFace f = rwFace(WidgetKind::FRAME, lit, t);
    paintShadows(p, box, f.radius, f.outer);
    QPainterPath body;
    body.addRoundedRect(QRectF(box).adjusted(0.75, 0.75, -0.75, -0.75), f.radius, f.radius);
    p.fillPath(body, rwAlpha(t.night, 0.85));
    const auto litFromTop = [&p, &t](const QPainterPath& path, double share) {   // backdrop.css: 140px of the neon at the top
      const QRectF r = path.boundingRect();
      QLinearGradient wash(r.topLeft(), r.topLeft() + QPointF(0, 140));
      wash.setColorAt(0, rwAlpha(t.a, share));
      wash.setColorAt(1, rwAlpha(t.a, 0));
      p.fillPath(path, wash);
    };
    litFromTop(body, 0.12);
    if (parts.controls) {
      const QRectF panel = QRectF(parts.controls->geometry()).adjusted(PAD_X, parts.header ? PANEL_GAP : PAD_Y, -PAD_X, -(WRAP_GAP + PAD_Y));
      if (panel.height() > 1) {   // the last frames of a fold leave the row shorter than its pads: no inverted panel
        QPainterPath inner;
        inner.addRoundedRect(panel, PANEL_RADIUS, PANEL_RADIUS);
        p.fillPath(inner, t.night);
        litFromTop(inner, 0.10);
      }
    }
    paintShadows(p, box, f.radius, f.inset);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(f.border, 1.5));
    p.drawPath(body);
  }

  void paintRetrowaveSky(QPainter& p, const QRect& area, const QRect& clip, const RetrowaveTokens& t) {
    QLinearGradient sky(area.topLeft(), area.bottomLeft());
    sky.setColorAt(0, t.skyTop);
    sky.setColorAt(t.skyMidAt, t.skyMid);
    sky.setColorAt(1, t.skyBottom);
    const QRect r = clip.intersected(area);
    p.fillRect(r, sky);
    for (int x = area.left() + ((r.left() - area.left()) / GRID_PX) * GRID_PX; x <= r.right(); x += GRID_PX)
      p.fillRect(QRect(x, r.top(), 1, r.height()), t.grid);
    for (int y = area.top() + ((r.top() - area.top()) / GRID_PX) * GRID_PX; y <= r.bottom(); y += GRID_PX)
      p.fillRect(QRect(r.left(), y, r.width(), 1), t.grid);
  }

}  // namespace stencil::support
