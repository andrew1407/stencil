#include "windowCorners.hpp"

#include <QDockWidget>
#include <QEvent>
#include <QObject>
#include <QStyle>
#include <QWidget>

namespace stencil::gui::chatdock {

  namespace {
    QString windowCornersOf(const QWidget* w) {
      const QWidget* win = w->window();
      if (!win || win->isFullScreen()) return {};   // a full screen has no rounded corner to follow
      if (const auto* dock = qobject_cast<const QDockWidget*>(win); dock && dock->isFloating()) return QStringLiteral("float");
      const QRect r(w->mapTo(win, QPoint()), w->size());
      if (r.bottom() < win->height() - 2) return {};
      return QString(r.left() <= 1 ? QStringLiteral("l") : QString()) + (r.right() >= win->width() - 2 ? QStringLiteral("r") : QString());
    }

    class WindowCornerFit : public QObject {
     public:
      explicit WindowCornerFit(QWidget* body) : QObject(body), body(body) {
        this->body->installEventFilter(this);
        if (QWidget* dock = this->body->parentWidget()) dock->installEventFilter(this);
        fit();
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() == QEvent::Move || e->type() == QEvent::Resize || e->type() == QEvent::Show) fit();
        return QObject::eventFilter(o, e);
      }

     private:
      void fit() {
        const QString now = windowCornersOf(body);
        if (body->property("windowCorner").toString() == now) return;
        QWidget* bar = body->parentWidget() ? body->parentWidget()->findChild<QWidget*>(QStringLiteral("chatTitleBar")) : nullptr;
        for (QWidget* w : {body, body->findChild<QWidget*>(QStringLiteral("chatInputArea")), bar}) {
          if (!w) continue;
          w->setProperty("windowCorner", now);
          w->style()->unpolish(w);
          w->style()->polish(w);
          w->update();
        }
      }

      QWidget* body;
    };
  }  // namespace

  void fitWindowCorners(QWidget* body) {
    if (!body || body->property("windowCornerFit").toBool()) return;
    body->setProperty("windowCornerFit", true);
    new WindowCornerFit(body);
  }

}  // namespace stencil::gui::chatdock
