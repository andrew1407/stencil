#pragma once
// The dress a toast wears (browser css/components/notifications.css and, under the skin,
// css/webcore/notices.css .notify-toast): its face and ink, the sheet that boxes it, and the
// title strip the skin lays over its top edge.
#include "logoStageRules.hpp"
#include "skin/SkinLookStrategy.hpp"
#include "skinPrefs.hpp"
#include "vice/inks.hpp"
#include "theme.hpp"
#include "ModalBackdrop.hpp"

#include <QColor>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QPointer>
#include <QLinearGradient>
#include <QPainter>
#include <QString>
#include <QWidget>

namespace stencil::gui {

  struct ToastDress {
    QColor bg, ink, titleA, titleB;
    QColor border;        // the alert sheet's frame, or retrowave's tube; invalid under the other looks
    QColor glyph;         // a skin's glyph ink (SkinLookStrategy::toastInks); invalid elsewhere
    int radius = -1;      // a skin's box corner; -1 under the other looks
    bool skinned = false;
    bool neon = false;    // retrowave windows.css: a night panel in the accent's tube, its light round it (ToastNeonLight)
  };

  inline ToastDress toastDress(bool special, bool error, const QColor& normalBg, const QColor& errorBg) {
    const support::LogoStageConfig& stage = support::logoStageConfig();
    const support::SkinBevel bevel = support::skinTraits().hasBevelChrome ? support::skinBevel() : support::SkinBevel{};
    ToastDress d;
    d.skinned = bevel.hilight.isValid();
    // Gold under the skin too: the browser sets a show's notice inline, over the face rule.
    d.bg = special ? QColor(stage.toastGold) : d.skinned ? bevel.face : error ? errorBg : normalBg;
    d.ink = special ? QColor(stage.toastInk) : d.skinned ? bevel.ink : QColor(Qt::white);
    d.titleA = bevel.title;
    d.titleB = bevel.titleB;
    // The alert sheet's face, ink and frame (browser css/aqua/notices.css); a show's notice keeps its gold.
    if (const auto pal = special ? std::nullopt : support::skinLook().palette(support::skinDark()); pal && support::skinTraits().hasAlertSheet) {
      d.bg = pal->bgContainer;
      d.ink = pal->textMain;
      d.border = pal->borderMain;
    }
    if (support::skinTraits().hasBandToast && !special) {   // browser css/vice/windows.css: the game's help box, a sheer black band
      d.bg = support::VC_TIP_BAND;
      d.ink = QColor(0xd8, 0xd8, 0xdc);
    }
    // windows.css .notify-toast: the panel's night and its ink, whatever the kind; a show's notice keeps its gold.
    if (const auto pal = special || !support::skinTraits().hasNeonTiles ? std::nullopt : support::skinLook().palette(support::skinDark())) {
      d.bg = pal->neonPanel;
      d.ink = pal->textMain;
      d.border = pal->neon;
      d.neon = true;
    }
    if (const auto skin = special ? std::nullopt : support::skinLook().toastInks()) {
      d.bg = skin->face;
      d.ink = skin->ink;
      d.border = skin->rim;
      d.radius = skin->radius;
      d.glyph = error ? skin->failGlyph : skin->glyph;
    }
    return d;
  }

  // Browser .notify-toast padding (10/12; skinned 23/12/8/8, the 23 the title strip's room) less
  // the 2px QSS border; a show's notice gives a pixel back to its taller mark, so pills match.
  inline QString toastSheet(const ToastDress& d, bool special) {
    const auto rgba = [](const QColor& c) { return QStringLiteral("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha()); };
    if (d.radius >= 0)   // the skin's box: its 1px rule off the 10/12 padding
      return QString("QLabel#toast { background: %1; color: %2; font-weight: 500; padding: 9px 11px; border: 1px solid %3; border-radius: %4px; }")
          .arg(rgba(d.bg), d.ink.name(), rgba(d.border)).arg(d.radius);
    if (d.neon)   // the tube's pixel comes off the padding; its corner is the light's (ModalBackdrop's ring)
      return QString("QLabel#toast { background: %1; color: %2; padding: 5px 7px; border: 1px solid %3; border-radius: 10px; }")
          .arg(d.bg.name(), d.ink.name(), d.border.name());
    if (d.border.isValid()) {   // the alert sheet hangs off the top edge: square above, rounded below
      return QString("QLabel#toast { background: %1; color: %2; padding: 6px 10px; border: 1px solid %3; "
                     "border-top-left-radius: 0; border-top-right-radius: 0; "
                     "border-bottom-left-radius: 8px; border-bottom-right-radius: 8px; }")
          .arg(d.bg.name(), d.ink.name(), d.border.name());
    }
    if (!d.skinned)   // vice's band has no corner, and is sheer
      return QString("QLabel#toast { background: %1; color: %2; padding: %3px 8px; border-radius: %4px; }")
          .arg(d.bg.alpha() < 255 ? QStringLiteral("rgba(%1, %2, %3, %4)").arg(d.bg.red()).arg(d.bg.green()).arg(d.bg.blue()).arg(d.bg.alpha())
                                  : d.bg.name(),
               d.ink.name())
          .arg(special ? 5 : 6)
          .arg(support::skinTraits().toastRadiusPx);
    const support::SkinBevel bevel = support::skinBevel();
    return QString("QLabel#toast { background: %1; color: %2; border-radius: 0; "
                   "padding: %3px 10px 6px 6px; "
                   "border-top: 2px solid %4; border-left: 2px solid %4; "
                   "border-bottom: 2px solid %5; border-right: 2px solid %5; }")
        .arg(d.bg.name(), d.ink.name())
        .arg(special ? 20 : 21)
        .arg(bevel.hilight.name(), bevel.dark.name());
  }

  // Retrowave's light round a notice (windows.css box-shadow): a sibling under the toast, reaching past it, painted by
  // the skin's dialog ring at the toast's own veil.
  class ToastNeonLight : public QWidget {
   public:
    static constexpr int REACH = 50;   // px: the 32px halo's 3 sigma

    ToastNeonLight(QWidget* toast, QGraphicsOpacityEffect* fx) : QWidget(toast->parentWidget()), toast(toast), veil(fx) {
      setObjectName(QStringLiteral("toastNeon"));
      setAttribute(Qt::WA_TransparentForMouseEvents);
      setProperty(support::ModalBackdrop::ABOVE_PROPERTY, true);
      QObject::connect(fx, &QGraphicsOpacityEffect::opacityChanged, this, [this] { update(); });
      QObject::connect(toast, &QObject::destroyed, this, &QObject::deleteLater);
      toast->installEventFilter(this);
      place();
    }

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      const QEvent::Type t = event->type();
      if (watched == toast && (t == QEvent::Move || t == QEvent::Resize || t == QEvent::Show || t == QEvent::Hide)) place();
      return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent*) override {
      if (!support::ModalBackdrop::skinRing()) return;
      QPainter p(this);
      support::ModalBackdrop::skinRing()(p, rect().adjusted(REACH, REACH, -REACH, -REACH), veil ? veil->opacity() : 1.0);
    }

   private:
    void place() {
      if (!toast) return;
      setGeometry(toast->geometry().adjusted(-REACH, -REACH, REACH, REACH));
      setVisible(toast->isVisible());
      stackUnder(toast);
    }

    QPointer<QWidget> toast;
    QPointer<QGraphicsOpacityEffect> veil;   // the toast's own fade, painted through as the ring's level
  };

  // The strip the skin's notice wears (browser .notify-toast::before): the title gradient across
  // the top edge, inset past the bevel, following the pill's own width.
  class ToastTitleStrip : public QWidget {
   public:
    static constexpr int INSET = 3, HEIGHT = 15;

    ToastTitleStrip(QWidget* toast, const QColor& a, const QColor& b) : QWidget(toast), from(a), to(b) {
      setObjectName(QStringLiteral("toastTitle"));
      setAttribute(Qt::WA_TransparentForMouseEvents);
      toast->installEventFilter(this);
      place();
    }

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
      if (watched == parentWidget() && event->type() == QEvent::Resize) place();
      return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent*) override {
      QLinearGradient g(0, 0, width(), 0);
      g.setColorAt(0, from);
      g.setColorAt(1, to);
      QPainter p(this);
      p.fillRect(rect(), g);
    }

   private:
    void place() {
      setGeometry(INSET, INSET, parentWidget()->width() - 2 * INSET, HEIGHT);
      raise();
    }

    QColor from, to;
  };

}  // namespace stencil::gui
