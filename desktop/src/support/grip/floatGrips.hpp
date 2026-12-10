#pragma once
// The floating chat's resize handles (browser chat/resize.css .chat-float-handle-* and the floating .chat-resizer): a
// bar centred on each edge and a dot in each corner, the grip's ink at rest and its lit ink under the pointer, and a
// drag that moves that side of the window. Shown only while the window floats. Q_OBJECT-free, no MOC.
#include "../dockGrip.hpp"

#include <QDockWidget>
#include <QEvent>
#include <QPointer>

#include <array>

namespace stencil::gui {

  class FloatGrip : public DockHoverOverlay {
   public:
    static constexpr int EDGE = 6, CORNER = 14, SE_CORNER = 16;   // resize.css: the strips' and the corners' boxes
    static constexpr double BAR = 44, BAR_HOT = 68, DOT = 6, DOT_HOT = 8;

    FloatGrip(QWidget* window, Qt::Edges edges) : DockHoverOverlay(window), edges(edges) {
      const bool corner = (edges & (Qt::LeftEdge | Qt::RightEdge)) && (edges & (Qt::TopEdge | Qt::BottomEdge));
      const bool falling = edges == (Qt::TopEdge | Qt::LeftEdge) || edges == (Qt::BottomEdge | Qt::RightEdge);
      setCursor(corner ? (falling ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor)
                       : (edges & (Qt::TopEdge | Qt::BottomEdge)) ? Qt::SizeVerCursor : Qt::SizeHorCursor);
    }
    // `square`: webcore's flat bars and no dots.
    void setInk(const QColor& rest, const QColor& lit, bool square) {
      this->rest = rest, this->hotInk = lit, this->square = square;
      update();
    }
    // resize.css: n and w run 14px clear of both corners, s and e 14 and 20 (the SE handle is 16 square).
    void place() {
      const int w = parentWidget()->width(), h = parentWidget()->height();
      QRect r;
      if (edges == Qt::TopEdge) r = QRect(CORNER, 0, w - 2 * CORNER, EDGE);
      else if (edges == Qt::BottomEdge) r = QRect(CORNER, h - EDGE, w - CORNER - 20, EDGE);
      else if (edges == Qt::RightEdge) r = QRect(w - EDGE, CORNER, EDGE, h - CORNER - 20);
      else if (edges == Qt::LeftEdge) r = QRect(0, CORNER, EDGE, h - 2 * CORNER);
      else {
        const int s = edges == (Qt::BottomEdge | Qt::RightEdge) ? SE_CORNER : CORNER;
        r = QRect((edges & Qt::RightEdge) ? w - s : 0, (edges & Qt::BottomEdge) ? h - s : 0, s, s);
      }
      setGeometry(r);
      raise();
    }

   protected:
    void enterEvent(QEnterEvent*) override { setHot(true); }
    void leaveEvent(QEvent*) override { if (!dragging) setHot(false); }
    void mousePressEvent(QMouseEvent* e) override {
      if (e->button() != Qt::LeftButton) return;
      dragging = true;
      grab = e->globalPosition().toPoint();
      from = window()->geometry();
    }
    void mouseMoveEvent(QMouseEvent* e) override {
      if (!dragging) return;
      const QPoint d = e->globalPosition().toPoint() - grab;
      const QSize least = window()->minimumSize().expandedTo(QSize(120, 80));
      QRect r = from;
      if (edges & Qt::LeftEdge) r.setLeft(std::min(from.left() + d.x(), from.right() + 1 - least.width()));
      if (edges & Qt::RightEdge) r.setRight(std::max(from.right() + d.x(), from.left() + least.width() - 1));
      if (edges & Qt::TopEdge) r.setTop(std::min(from.top() + d.y(), from.bottom() + 1 - least.height()));
      if (edges & Qt::BottomEdge) r.setBottom(std::max(from.bottom() + d.y(), from.top() + least.height() - 1));
      window()->setGeometry(r);
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
      if (e->button() != Qt::LeftButton) return;
      dragging = false;
      if (!underMouse()) setHot(false);
    }
    void paintEvent(QPaintEvent*) override {
      const bool corner = width() == height();
      if (!rest.isValid() || (square && corner)) return;
      QPainter p(this);
      p.setRenderHint(QPainter::Antialiasing, !square);
      QRectF mark;
      if (corner) {
        const double d = DOT + (DOT_HOT - DOT) * hot;
        const double inset = edges == (Qt::BottomEdge | Qt::RightEdge) ? 7 : width() / 2.0;   // the SE dot 7px in
        const QPointF c((edges & Qt::RightEdge) ? width() - inset : inset, (edges & Qt::BottomEdge) ? height() - inset : inset);
        mark = QRectF(c.x() - d / 2, c.y() - d / 2, d, d);
      } else {
        const double len = BAR + (BAR_HOT - BAR) * hot;
        mark = width() > height() ? QRectF((width() - len) / 2, (height() - 3) / 2.0, len, 3)
                                  : QRectF((width() - 3) / 2.0, (height() - len) / 2, 3, len);
      }
      p.setPen(Qt::NoPen);
      p.setBrush(lit(rest, hotInk));
      const double radius = square ? 0 : corner ? mark.width() / 2 : 2;
      p.drawRoundedRect(mark, radius, radius);
    }

   private:
    Qt::Edges edges;
    QColor rest, hotInk;
    bool square = false;
    bool dragging = false;
    QPoint grab;
    QRect from;
  };

  // The eight handles of one dock, placed on every resize and shown while it floats.
  class FloatGrips : public QObject {
   public:
    explicit FloatGrips(QDockWidget* dock) : QObject(dock), dock(dock) {
      const Qt::Edges all[] = {Qt::TopEdge, Qt::BottomEdge, Qt::LeftEdge, Qt::RightEdge, Qt::TopEdge | Qt::LeftEdge,
                               Qt::TopEdge | Qt::RightEdge, Qt::BottomEdge | Qt::LeftEdge, Qt::BottomEdge | Qt::RightEdge};
      for (size_t i = 0; i < grips.size(); ++i) {
        grips[i] = new FloatGrip(dock, all[i]);
        grips[i]->setObjectName(QStringLiteral("chatFloatGrip"));
        grips[i]->hide();
      }
      dock->installEventFilter(this);
      QObject::connect(dock, &QDockWidget::topLevelChanged, this, [this] { sync(); });
    }
    void setInk(const QColor& rest, const QColor& lit, bool square) {
      for (FloatGrip* g : grips) g->setInk(rest, lit, square);
    }
    void sync() {
      const bool on = dock && dock->isFloating() && dock->isVisible() && !dock->isFullScreen();
      for (FloatGrip* g : grips) {
        if (on) g->place();
        g->setVisible(on);
      }
    }

   protected:
    bool eventFilter(QObject* o, QEvent* e) override {
      if (o == dock && (e->type() == QEvent::Resize || e->type() == QEvent::Show || e->type() == QEvent::LayoutRequest)) sync();
      return false;
    }

   private:
    QPointer<QDockWidget> dock;
    std::array<FloatGrip*, 8> grips{};
  };

}  // namespace stencil::gui
