#include "modalChrome.hpp"
#include "modalChromeShared.hpp"
#include "iconSet.hpp"
#include "ShimmerOverlay.hpp"
#include "../skinPrefs.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QColor>
#include <QDialog>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPointer>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    // Frameless (browser parity), so the HEADER is the drag handle.
    class HeaderDrag : public QObject {
     public:
      HeaderDrag(QWidget* header, QDialog* dlg) : QObject(header), dlg(dlg) {
        header->installEventFilter(this);
      }

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        auto* me = static_cast<QMouseEvent*>(e);
        switch (e->type()) {
          // The cursor has to tell the truth about a header that will not move.
          case QEvent::Enter:
            if (auto* w = qobject_cast<QWidget*>(o))
              w->setCursor(movable() ? Qt::OpenHandCursor : Qt::ArrowCursor);
            break;
          case QEvent::MouseButtonPress:
            if (movable() && me->button() == Qt::LeftButton) {
              grab = me->globalPosition().toPoint() - dlg->frameGeometry().topLeft();
              on = true;
            }
            break;
          case QEvent::MouseMove:
            if (on && dlg) dlg->move(me->globalPosition().toPoint() - grab);
            break;
          case QEvent::MouseButtonRelease:
            on = false;
            break;
          default:
            break;
        }
        return QObject::eventFilter(o, e);
      }

     private:
      /* Only a top-level window moves. execMaybePopover reparents this same dialog into the
       * popover overlay as a plain child, where move() reads the GLOBAL points below as
       * parent-relative and throws the panel out of the overlay it is anchored to. */
      bool movable() const { return dlg && dlg->isWindow(); }

      QPointer<QDialog> dlg;
      QPoint grab;
      bool on = false;
    };

    // The stretch after the close dot that centres the title; returns the dot's width, for the
    // right side to balance.
    int balanceCloseDot(QHBoxLayout* header, QWidget* close) {
      header->insertStretch(header->indexOf(close) + 1, 1);
      return close->sizeHint().width();
    }
    // A skin inks its words through its sheet, not the palette: its title glyph takes the skin's own glyph ink.
    QColor headerGlyphInk(const QDialog* dlg) {
      if (support::skin() == support::Skin::DEFAULT) return dlg->palette().color(QPalette::WindowText);
      return support::skinLook().iconInk(Palette{}, support::skinDark());
    }
    // The Close glyph in the pill's own words (browser .ic: currentColor), white on a tile's Close.
    QColor closePillInk(QPushButton* close) {
      close->ensurePolished();
      return close->palette().color(QPalette::ButtonText);
    }
  }  // namespace

  ModalChrome installModalChrome(QDialog* dlg, const QString& iconName, const QString& title) {
    ModalChrome c;
    // Translucent window so the shell's rounded corners clip; the QSS half lives in theme.cpp.
    dlg->setProperty("modalChrome", true);
    dlg->setWindowFlag(Qt::FramelessWindowHint, true);
    dlg->setAttribute(Qt::WA_TranslucentBackground, true);
    auto* outer = new QVBoxLayout(dlg);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto* shell = new QWidget(dlg);
    shell->setObjectName(QStringLiteral("modalShell"));
    shell->setAttribute(Qt::WA_StyledBackground, true);
    outer->addWidget(shell);
    c.root = new QVBoxLayout(shell);
    // Dividers run edge to edge, so the root carries no margins; 1px inset keeps children off the border.
    c.root->setContentsMargins(1, 1, 1, 1);
    c.root->setSpacing(0);

    auto* headerW = new QWidget(shell);
    headerW->setObjectName(QStringLiteral("modalHeader"));
    headerW->setCursor(Qt::OpenHandCursor);
    new HeaderDrag(headerW, dlg);
    auto* header = new QHBoxLayout(headerW);
    const ModalPads pads = modalPads(dlg);
    header->setContentsMargins(pads.x, pads.header, pads.x, pads.header);
    if (const auto skin = support::skinLook().modalHeaderMargins()) header->setContentsMargins(*skin);
    header->setSpacing(8);
    if (!iconName.isEmpty()) {
      c.glyph = new QLabel(dlg);
      c.iconName = iconName;
      c.glyph->setPixmap(themedIcon(iconName, headerGlyphInk(dlg), 18).pixmap(18, 18));
      header->addWidget(c.glyph);
    }
    auto* titleLbl = new QLabel(title, dlg);
    titleLbl->setObjectName(QStringLiteral("modalTitle"));
    header->addWidget(titleLbl);
    header->addStretch(1);
    c.close = new QPushButton(QObject::tr("Close"), dlg);
    c.close->setObjectName(QStringLiteral("modalClosePill"));
    c.close->setCursor(Qt::PointingHandCursor);   // the hand over Close, as over any button
    c.close->setProperty(SHIMMER_RADIUS_PROPERTY, 13);   // its QSS radius, so the sweep stays inside
    const QColor closeInk = closePillInk(c.close);
    c.close->setIcon(labelIcon("x", closeInk, 14));
    if (support::skinTraits().hasGlyphClose) {
      c.close->setText(QString());
      c.close->setIcon(QIcon(themedIcon("x", closeInk, 14).pixmap(QSize(14, 14))));
      c.close->setIconSize(QSize(14, 14));
    }
    c.close->setCursor(Qt::PointingHandCursor);
    // Never the default button: Enter in a form must not dismiss the dialog.
    c.close->setAutoDefault(false);
    c.close->setDefault(false);
    QObject::connect(c.close, &QPushButton::clicked, dlg, &QDialog::reject);
    if (support::skinTraits().hasCloseLight) {   // the aqua skin's red dot leads the title strip, bare (qss/aqua/windows.qss)
      c.close->setText(QString());
      c.close->setIcon(QIcon());
      header->insertWidget(0, c.close);
      header->addSpacing(balanceCloseDot(header, c.close));
    } else {
      header->addWidget(c.close);
    }
    c.root->addWidget(headerW);
    c.root->addWidget(modalDivider(dlg));

    c.body = new QVBoxLayout;
    c.body->setContentsMargins(pads.x, pads.body, pads.x, pads.body);
    c.body->setSpacing(BODY_SPACING);
    c.root->addLayout(c.body, 1);
    // Deferred a turn, because the caller fills the body after this returns.
    installHoverShimmerLater(dlg);
    return c;
  }


  ConfirmChoice confirmModalChoice(QWidget* parent, const ConfirmSpec& spec) {
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("stencilConfirmModal"));
    dlg.setWindowTitle(spec.title);
    ModalChrome chrome = installModalChrome(&dlg, spec.titleIcon, spec.title);
    auto* msg = new QLabel(spec.message, &dlg);
    msg->setObjectName(QStringLiteral("confirmMessage"));
    msg->setTextFormat(Qt::PlainText);   // it may carry a paired peer's device or project name: data, never markup
    msg->setWordWrap(true);
    msg->setTextInteractionFlags(Qt::NoTextInteraction);
    QSizePolicy wrap(QSizePolicy::Preferred, QSizePolicy::Minimum);
    wrap.setHeightForWidth(true);
    msg->setSizePolicy(wrap);
    chrome.body->addWidget(msg);
    QHBoxLayout* footer = addModalFooter(chrome);
    auto* cancelBtn = new QPushButton(spec.cancelLabel, &dlg);
    makeModalCta(cancelBtn, QStringLiteral("x"));
    footer->addWidget(cancelBtn);
    // Browser order: the askAlt third button sits between Cancel and Confirm.
    bool altPicked = false;
    if (!spec.altLabel.isEmpty()) {
      auto* altBtn = new QPushButton(spec.altLabel, &dlg);
      makeModalCta(altBtn, spec.altIcon);
      footer->addWidget(altBtn);
      QObject::connect(altBtn, &QPushButton::clicked, &dlg, [&altPicked, &dlg] {
        altPicked = true;
        dlg.accept();
      });
    }
    auto* okBtn = new QPushButton(spec.confirmLabel, &dlg);
    // Never Cancel's ✕ (browser confirmModal.js): two crosses read as two cancels.
    const QString okIcon = spec.confirmIcon == QLatin1String("x") ? QStringLiteral("check") : spec.confirmIcon;
    if (spec.danger) {
      okBtn->setObjectName(QStringLiteral("dangerButton"));
      okBtn->setIcon(labelIcon(okIcon, modalCtaInk("--danger"), 14));
    } else {
      makeModalCta(okBtn, okIcon);
    }
    // Enter = Confirm (the browser focuses its confirm button); Escape rejects via QDialog.
    okBtn->setDefault(true);
    okBtn->setAutoDefault(true);
    footer->addWidget(okBtn);
    QObject::connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(okBtn, &QPushButton::clicked, &dlg, [&spec, &dlg] { if (spec.beforeClose) spec.beforeClose(); dlg.accept(); });
    // Browser: shared .app-modal width, height sized to the question alone. A wrapped QLabel's
    // sizeHint guesses a two-line box, so the height comes from the wrap at THIS width.
    dlg.setFixedWidth(MODAL_WIDTH);
    dlg.adjustSize();
    if (QLayout* root = dlg.layout(); root && root->hasHeightForWidth())
      dlg.resize(MODAL_WIDTH, qMin(dlg.height(), root->totalHeightForWidth(MODAL_WIDTH)));
    okBtn->setFocus();
    armFlight(dlg, spec.flight);
    if (dlg.exec() != QDialog::Accepted) return ConfirmChoice::CANCEL;
    return altPicked ? ConfirmChoice::ALT : ConfirmChoice::CONFIRM;
  }

  bool confirmModal(QWidget* parent, const ConfirmSpec& spec) {
    return confirmModalChoice(parent, spec) == ConfirmChoice::CONFIRM;
  }
  void retintModalChrome(ModalChrome& chrome, QDialog* dlg) {
    if (chrome.glyph) chrome.glyph->setPixmap(themedIcon(chrome.iconName, headerGlyphInk(dlg), 18).pixmap(18, 18));
    if (!chrome.close) return;
    if (support::skinTraits().hasCloseLight) return;   // the red dot stays bare
    chrome.close->style()->polish(chrome.close);
    const QColor txt = closePillInk(chrome.close);
    if (support::skinTraits().hasGlyphClose) chrome.close->setIcon(QIcon(themedIcon("x", txt, 14).pixmap(QSize(14, 14))));
    else chrome.close->setIcon(labelIcon("x", txt, 14));
  }

}  // namespace stencil::gui

