#include "popoverHalo.hpp"
#include "../../../support/modal/ModalBackdrop.hpp"
#include "../../../support/motionPrefs.hpp"

#include <QDialog>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPointer>
#include <QTimer>
#include <QWidget>

namespace stencil::gui {

  namespace {
    constexpr int REACH_PX = support::ModalBackdrop::RING_REACH_PX;
    constexpr const char* WINDOW_HALO_NAME = "windowHalo";

    // Where a halo stands: `w`'s box and the ring's reach round it.
    QRect around(const QWidget* w) { return w->geometry().adjusted(-REACH_PX, -REACH_PX, REACH_PX, REACH_PX); }

    // The ring round a `size` box set REACH_PX in, never over the box itself.
    void paintRing(QWidget* on, const QSize& size, double level) {
      const auto& ring = support::ModalBackdrop::skinRing();
      if (!ring || level <= 0) return;
      QPainter p(on);
      const QRect box(QPoint(REACH_PX, REACH_PX), size);
      p.setClipRegion(QRegion(on->rect()).subtracted(QRegion(box)));
      ring(p, box, level);
    }

    class PopoverHalo final : public QWidget {
     public:
      explicit PopoverHalo(QWidget* overlay) : QWidget(overlay->parentWidget()), overlay(overlay) {
        setObjectName(QStringLiteral("popoverHalo"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        overlay->installEventFilter(this);
        connect(overlay, &QObject::destroyed, this, &QObject::deleteLater);
        follow();
        setVisible(overlay->isVisible());
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        if (o != overlay) return false;
        switch (e->type()) {
          case QEvent::Move: case QEvent::Resize: case QEvent::ZOrderChange: follow(); break;
          case QEvent::Show: follow(); show(); break;
          case QEvent::Hide: hide(); break;
          default: break;
        }
        return false;
      }
      void paintEvent(QPaintEvent*) override { if (overlay) paintRing(this, overlay->size(), veil()); }

     private:
      // The overlay arrives and leaves on its own opacity effect; the light wears it too.
      double veil() {
        auto* fx = qobject_cast<QGraphicsOpacityEffect*>(overlay->graphicsEffect());
        if (fx != watched) {
          if (watched) disconnect(watched, nullptr, this, nullptr);
          watched = fx;
          if (fx) connect(fx, &QGraphicsOpacityEffect::opacityChanged, this, [this] { update(); });
        }
        return fx ? fx->opacity() : 1.0;
      }
      void follow() {
        setGeometry(around(overlay));
        stackUnder(overlay);
        update();
      }

      QPointer<QWidget> overlay;
      QPointer<QGraphicsOpacityEffect> watched;
    };

    class WindowHalo final : public QWidget {
     public:
      explicit WindowHalo(QDialog* dlg)
          : QWidget(dlg, Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint | Qt::WindowDoesNotAcceptFocus |
                             Qt::WindowTransparentForInput),
            dlg(dlg) {
        setObjectName(QString::fromLatin1(WINDOW_HALO_NAME));
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        dlg->installEventFilter(this);
        retry.setSingleShot(true);
        connect(&retry, &QTimer::timeout, this, [this] { update(); });
        if (dlg->isVisible()) place();
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        if (o != dlg) return false;
        switch (e->type()) {
          case QEvent::Move: case QEvent::Resize: if (isVisible()) follow(); break;
          case QEvent::Show: QTimer::singleShot(0, this, [this] { place(); }); break;   // once its native window exists
          case QEvent::Hide: hide(); break;
          default: break;
        }
        return false;
      }
      void paintEvent(QPaintEvent*) override {
        if (!dlg || !support::multiWindow() || support::ModalBackdrop::ringWaitsFor(dlg, retry)) return;
        paintRing(this, dlg->size(), 1.0);
      }

     private:
      void follow() {
        setGeometry(around(dlg));
        update();
      }
      void place() {
        if (!dlg || !dlg->isVisible() || !dlg->isWindow()) return;
        follow();
        show();
        attachHaloBelow(dlg, this);
      }

      QPointer<QDialog> dlg;
      QTimer retry;   // the next look while the dialog is veiled for its flight
    };
  }  // namespace

  void installPopoverHalo(QWidget* overlay) {
    if (overlay && overlay->parentWidget() && support::ModalBackdrop::skinRing()) new PopoverHalo(overlay);
  }

  void installWindowHalo(QDialog* dlg) {
    if (!dlg || !support::ModalBackdrop::skinRing()) return;
    if (dlg->findChild<QWidget*>(QString::fromLatin1(WINDOW_HALO_NAME), Qt::FindDirectChildrenOnly)) return;
    new WindowHalo(dlg);
  }

  // WEAK so builds without popoverHaloMac.mm link; MSVC has no weak symbols.
#if defined(_MSC_VER)
  void attachHaloBelow(QWidget*, QWidget*) {}
#else
  __attribute__((weak)) void attachHaloBelow(QWidget*, QWidget*) {}
#endif

}  // namespace stencil::gui
