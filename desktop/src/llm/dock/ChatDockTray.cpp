// The attachment tray: chips, their scatter-on-remove, the tray's visibility.
// Split out of ChatDock.cpp; see chatDockShared.hpp for the shared constants.
#include "ChatDock.hpp"
#include "chatDockShared.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/motionPrefs.hpp"
#include "chatWidgets.hpp"
#include "iconSet.hpp"
#include "tipContent.hpp"
#include "../../support/sheets/chatSheets.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QFileInfo>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPointer>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QAbstractAnimation>
#include <QFontMetrics>
#include <functional>
#include "../../support/sheets/solidBorders.hpp"

namespace stencil::gui {

  using namespace chatdock;
  namespace {

    // A 22px rounded square, cropped to fill; hovering magnifies it (.chat-thumb-preview).
    void addChipThumb(QFrame* chip, QHBoxLayout* lay, const QImage& full, const QString& label) {
      auto* pic = new QLabel(chip);
      pic->setObjectName(QStringLiteral("chatAttachThumb"));
      pic->setFixedSize(22, 22);
      pic->setAlignment(Qt::AlignCenter);
      pic->setPixmap(roundedPicture(full, QSize(20, 20), 5, chip->devicePixelRatioF(), true));
      new HoverPreview(pic, full, label);
      lay->addWidget(pic);
    }

    // The chip scatters AND fades, and the tray only rebuilds once it has gone - rebuilding at once
    // snapped the composer mid-flight. The neighbours' slide is eased in (user feedback).
    void chipLeave(QWidget* dock, QFrame* chip, const std::function<void()>& remove) {
      if (chip->property("chatChipLeaving").toBool()) return;   // one click is enough
      chip->setProperty("chatChipLeaving", true);
      // Nothing may move: the slot closes NOW, unheld (browser chipLeave) — the
      // rebuild remove() runs is what drops this chip.
      if (support::motionReduced()) { remove(); return; }
      DisintegrateOverlay::over(chip, dock->window(), DisintegrateOverlay::Sweep::FALL,
                                CHAT_SCATTER_COLS, CHAT_SCATTER_ROWS, 0,
                                chip->palette().color(QPalette::WindowText));
      // Fade the chip itself out (the scatter replaces it visually) WITHOUT hiding
      // or deleting it — an invisible chip still holds its slot for the hold+squeeze.
      for (QVariantAnimation* a : chip->findChildren<QVariantAnimation*>()) a->stop();
      auto* fx = qobject_cast<QGraphicsOpacityEffect*>(chip->graphicsEffect());
      if (!fx) { fx = veilBehindDust(chip); fx->setOpacity(1.0); }
      auto* fade = new QVariantAnimation(chip);
      fade->setDuration(support::motionMs(CHAT_LEAVE_MS));
      fade->setStartValue(fx->opacity());
      fade->setEndValue(0.0);
      fade->setEasingCurve(QEasingCurve::OutCubic);
      QPointer<QGraphicsOpacityEffect> fxp(fx);
      QObject::connect(fade, &QVariantAnimation::valueChanged, chip,
                       [fxp](const QVariant& v) { if (fxp) fxp->setOpacity(v.toDouble()); });
      fade->start(QAbstractAnimation::DeleteWhenStopped);
      // Hold the slot while the scatter reads, then collapse the width gently so the
      // surviving chips glide over (browser .chat-attach-chip.leaving parity).
      QTimer::singleShot(support::motionMs(CHAT_CHIP_HOLD_MS), chip, [dock, chip, remove] {
        auto* squeeze = new QVariantAnimation(chip);
        squeeze->setDuration(support::motionMs(CHAT_LEAVE_MS));
        squeeze->setStartValue(chip->width());
        squeeze->setEndValue(0);
        squeeze->setEasingCurve(QEasingCurve::InOutCubic);
        QObject::connect(squeeze, &QVariantAnimation::valueChanged, chip,
                         [chip](const QVariant& v) { chip->setMaximumWidth(v.toInt()); });
        squeeze->start(QAbstractAnimation::DeleteWhenStopped);
        QTimer::singleShot(support::motionMs(CHAT_LEAVE_MS), dock, [chip, remove] {
          chip->deleteLater();
          remove();
        });
      });
    }

  }  // namespace

  void ChatDock::refreshAttachmentTray() {
    auto* row = qobject_cast<QHBoxLayout*>(cmp.attachTray->layout());
    if (!row) return;
    cmp.attachTray->setStyleSheet(stencil::support::solidSheet(support::chatAttachChipSheet(paletteCache)));
    // Drop the previous chips (the trailing stretch is re-added last).
    while (QLayoutItem* item = row->takeAt(0)) {
      if (QWidget* w = item->widget()) w->deleteLater();
      delete item;
    }
    // One chip per queued attachment. `index` is captured by value, and every removal rebuilds the
    // whole row, so the handlers can never act on a stale position.
    const auto addChip = [this, row](const QString& label, const QString& tip, std::function<void()> remove,
                                     const QImage& full = QImage()) {
      auto* chip = new QFrame(cmp.attachTray);
      chip->setObjectName("chatAttachChip");
      auto* lay = new QHBoxLayout(chip);
      lay->setContentsMargins(3, 3, 7, 3);   // composer.css .chat-attach-chip: 3px 7px 3px 3px, 5px apart
      lay->setSpacing(5);
      if (!full.isNull()) addChipThumb(chip, lay, full, label);
      auto* text = makePlainLabel(label, chip);   // a dropped filename is untrusted
      // A long filename must not widen the DOCK (the tray fed minimumSizeHint, which
      // both auto-grew the panel and blocked shrinking it) — elide, tooltip has it all.
      const QFontMetrics chipFm(text->font());
      text->setText(chipFm.elidedText(label, Qt::ElideMiddle, CHIP_NAME_MAX_PX));
      // The full name/size live on the LABEL. The thumbnail deliberately carries no tooltip: it opens
      // the hover preview, and a Qt tooltip over that covered the picture it described.
      setPlainToolTip(text, tip);   // it starts with the file name: data, never html
      lay->addWidget(text);
      auto* rm = new QToolButton(chip);
      rm->setObjectName("chatAttachRemove");
      rm->setIconSize(QSize(12, 12));   // the browser's .chat-hbtn round icon('x', 12)
      rm->setFixedSize(support::skinLook().attachRemoveSize());
      const QColor own = support::skinLook().attachRemoveInk();
      rm->setIcon(themedIcon(QStringLiteral("x"), own.isValid() ? own : paletteCache.neon.isValid() ? paletteCache.neon : paletteCache.textMuted, 12));
      rm->setAccessibleName(QStringLiteral("Remove attachment"));  // no tooltip — the × says it
      connect(rm, &QToolButton::clicked, this, [this, remove, chip] { chipLeave(this, chip, remove); });
      lay->addWidget(rm);
      row->addWidget(chip);
    };

    for (int i = 0; i < cmp.images.size(); ++i) {
      const QImage& img = cmp.images.at(i);
      // A pasted picture is the browser's clipboard file, image.png.
      const QString name = i < cmp.imageNames.size() && !cmp.imageNames.at(i).isEmpty() ? cmp.imageNames.at(i) : QStringLiteral("image.png");
      addChip(name, QStringLiteral("%1 (%2×%3)").arg(name, QString::number(img.width()), QString::number(img.height())),
              [this, i] {
                if (i < cmp.images.size()) {
                  cmp.images.removeAt(i);
                  if (i < cmp.imageNames.size()) cmp.imageNames.removeAt(i);
                }
                refreshAttachmentTray();
              },
              img);
    }
    if (!cmp.videoPath.isEmpty()) {
      addChip(QFileInfo(cmp.videoPath).fileName(),
              QStringLiteral("Queued video — frames are sent, never the video (%1)").arg(cmp.videoPath),
              [this] {
                cmp.videoPath.clear();
                refreshAttachmentTray();
                emit videoDetached();
              });
    }
    row->addStretch(1);
    cmp.attachTray->setVisible(!cmp.images.isEmpty() || !cmp.videoPath.isEmpty());
  }
}  // namespace stencil::gui
