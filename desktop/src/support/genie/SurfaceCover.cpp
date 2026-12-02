#include "SurfaceCover.hpp"
#include "../vsync/OpaquePaint.hpp"

#include <QEvent>
#include <QPainter>
#include <QPointer>

#include <algorithm>

#include <utility>

namespace stencil::support::genie {

  SurfaceCover::SurfaceCover(QWidget* surface, Paint paint, Place place)
      : QWidget(surface), paint(std::move(paint)), place(std::move(place)) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setOpaquePaint(this, true);
    surface->installEventFilter(this);
    setGeometry(this->place(*surface));
    raise();
    show();
  }

  bool SurfaceCover::eventFilter(QObject* o, QEvent* e) {
    // Its surface resized, or a widget it is placed by (besideCover's view) moved or resized: placed again.
    if ((o == parentWidget() && e->type() == QEvent::Resize) || (o != parentWidget() && (e->type() == QEvent::Resize || e->type() == QEvent::Move)))
      setGeometry(place(*parentWidget()));
    return false;
  }

  void SurfaceCover::paintEvent(QPaintEvent*) {
    QPainter p(this);
    paint(p, *this);
  }

  SurfaceCover* fillCover(QWidget* surface, QColor fill) {
    return new SurfaceCover(surface, [fill](QPainter& p, const SurfaceCover& c) { p.fillRect(c.rect(), fill); });
  }

  SurfaceCover* groundCover(QWidget* surface, QPixmap ground) {
    return new SurfaceCover(surface, [ground](QPainter& p, const SurfaceCover& c) {
      const qreal dpr = ground.devicePixelRatio();
      p.drawPixmap(c.rect(), ground, QRectF(QPointF(c.mapTo(c.window(), QPoint(0, 0))) * dpr, QSizeF(c.size()) * dpr));
    });
  }

  SurfaceCover* besideCover(QWidget* host, QWidget* view, Qt::DockWidgetArea edge, QPixmap ground) {
    QPointer<QWidget> seen(view);
    auto* cover = new SurfaceCover(host, [ground](QPainter& p, const SurfaceCover& c) {
      const qreal dpr = ground.devicePixelRatio();
      p.drawPixmap(c.rect(), ground, QRectF(QPointF(c.mapTo(c.window(), QPoint(0, 0))) * dpr, QSizeF(c.size()) * dpr));
    }, [seen, edge](const QWidget& room) {
      if (!seen) return room.rect();
      const QRect v(seen->mapTo(&room, QPoint(0, 0)), seen->size());
      if (edge == Qt::LeftDockWidgetArea) return QRect(0, 0, std::max(0, v.left()), room.height());
      if (edge == Qt::TopDockWidgetArea) return QRect(0, 0, room.width(), std::max(0, v.top()));
      if (edge == Qt::BottomDockWidgetArea) return QRect(0, v.bottom() + 1, room.width(), std::max(0, room.height() - v.bottom() - 1));
      return QRect(v.right() + 1, 0, std::max(0, room.width() - v.right() - 1), room.height());
    });
    if (view) view->installEventFilter(cover);
    return cover;
  }

  SurfaceCover* edgeCover(QWidget* surface, QPixmap shot, Qt::DockWidgetArea edge) {
    const QSize at = shot.deviceIndependentSize().toSize();
    return new SurfaceCover(surface, [shot](QPainter& p, const SurfaceCover&) { p.drawPixmap(0, 0, shot); },
                            [at, edge](const QWidget& room) {
      return QRect(edge == Qt::RightDockWidgetArea ? room.width() - at.width() : 0,
                   edge == Qt::BottomDockWidgetArea ? room.height() - at.height() : 0, at.width(), at.height());
    });
  }

}  // namespace stencil::support::genie
