// Variant thumbnails and clearing the conversation.
#include "ChatDock.hpp"
#include "chatCardMotion.hpp"
#include "../../../support/menu/popupSlide.hpp"   // POPUP_GENIE_MS
#include "chatDockShared.hpp"
#include "../../../support/motion/DisintegrateOverlay.hpp"
#include "../../../support/motionPrefs.hpp"   // support::isDustAllowed()
#include "chatWidgets.hpp"
#include "iconSet.hpp"
#include "tipContent.hpp"
#include "../../../support/sheets/pinnedSize.hpp"

#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace stencil::gui {

  using namespace chatdock;

  namespace {
    // The toolbar's accent square (browser .btn-icon.chat-result-btn); restyleIcons re-inks it by name.
    void sizeResultButton(QToolButton* b, const QString& icon, const QColor& onAccent) {
      b->setProperty("chatAccent", true);
      b->setProperty(RESULT_ICON_PROPERTY, icon);
      support::pinSize(b, QSize(RESULT_BUTTON, RESULT_BUTTON));
      b->setIconSize(QSize(RESULT_ICON, RESULT_ICON));
      b->setIcon(themedIcon(icon, onAccent, RESULT_ICON));
    }
    // The card at layout index `i` leaves the transcript. Sliding / Transition: its entrance reversed, poured back
    // into its tail home or shrunk into its tail corner; else it falls as dust, as the cleared IMAGE does.
    void retireCard(QVBoxLayout* layout, int i, QScrollArea* scroll, QWidget* window) {
      QWidget* w = layout->itemAt(i)->widget();
      const bool moved = chatCardLeave(w, scroll);
      // Snapshot BEFORE the card leaves the layout, hosted on the WINDOW (the dock's content widget
      // paints over its children).
      if (!moved) DisintegrateOverlay::over(w, window, DisintegrateOverlay::Sweep::FALL,
                                CHAT_SCATTER_COLS, CHAT_SCATTER_ROWS,
                                DisintegrateOverlay::ITEM_MS,
                                w->palette().color(QPalette::WindowText));
      delete layout->takeAt(i);
      // Out of the layout but still painted while it fades; the fade owns the delete.
      if (moved) w->deleteLater(); else fadeOutAndDelete(w);
    }
  }  // namespace

  // Browser .chat-results: one column of framed cards, each as wide as the widest — the cover
  // thumbnail, the muted label ellipsised, then the download and open glyphs at the right edge.
  void ChatDock::appendVariants(const QVector<VariantCard>& variants) {
    if (variants.isEmpty()) return;
    QVBoxLayout* lay = appendTranscriptCard(0);
    auto* host = qobject_cast<QFrame*>(lay->parentWidget());
    // The strip sits bare in the transcript, as the browser's does; the frame is each card's own.
    if (host) host->setFrameShape(QFrame::NoFrame);
    lay->setContentsMargins(0, 0, 0, 0);
    auto* strip = new QWidget(host);
    strip->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    auto* column = new QVBoxLayout(strip);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8);
    for (const VariantCard& v : variants) {
      auto* card = new QFrame(strip);
      card->setObjectName(QStringLiteral("chatResult"));
      auto* row = new QHBoxLayout(card);
      row->setContentsMargins(7, 5, 7, 5);
      row->setSpacing(6);
      auto* thumb = new QLabel(card);
      thumb->setFixedSize(RESULT_THUMB, RESULT_THUMB);
      thumb->setPixmap(coverThumb(v.image, RESULT_THUMB, 5, borderCache, devicePixelRatioF()));
      new HoverPreview(thumb, v.image, v.label);   // carries the label; no tooltip beside it
      row->addWidget(thumb);
      auto* name = makePlainLabel(v.label, card);
      name->setText(name->fontMetrics().elidedText(v.label, Qt::ElideRight, RESULT_LABEL_MAX_PX));
      setPlainToolTip(name, v.label);   // the model chose it: data, not html
      row->addWidget(name);
      row->addStretch(1);
      const QImage img = v.image;
      const QString label = v.label;
      QToolButton* save = makeGhostButton(card, QStringLiteral("Download %1").arg(v.label));
      sizeResultButton(save, QStringLiteral("download"), paletteCache.onAccent);
      connect(save, &QToolButton::clicked, this, [this, img, label] {
        const QString path = QFileDialog::getSaveFileName(
            this, "Save variant", label + QStringLiteral(".png"), "PNG image (*.png)");
        if (!path.isEmpty()) img.save(path, "PNG");
      });
      row->addWidget(save);
      QToolButton* open = makeGhostButton(card, QStringLiteral("Open %1 in a new window").arg(v.label));
      sizeResultButton(open, QStringLiteral("external"), paletteCache.onAccent);
      open->setEnabled(!v.projectId.isEmpty());
      const QString pid = v.projectId;
      connect(open, &QToolButton::clicked, this,
              [this, pid] { emit openVariantRequested(pid); });
      row->addWidget(open);
      column->addWidget(card);
    }
    lay->addWidget(strip, 0, Qt::AlignLeft);
  }

  // Provider settings and the working image are NOT touched; the owner clears the model history.
  void ChatDock::clearConversation() {
    clearPending();
    // Backwards so the indices stay valid; cmp.suggest and the bottom stretch ARE the empty state.
    bool wiped = false;
    for (int i = log.transcriptLayout->count() - 1; i >= 0; --i) {
      QLayoutItem* item = log.transcriptLayout->itemAt(i);
      QWidget* w = item ? item->widget() : nullptr;
      if (!w || w == cmp.suggest) continue;
      // Anything REMOVED means the empty state waits, even when over() declined the grab.
      wiped = true;
      retireCard(log.transcriptLayout, i, scroll, window());
    }
    clearAttachments();
    // Rows out first, THEN the placeholder (browser chat/view.js restoreEmptyState) — and
    // only while something is actually falling in front of it (browser wipeDurationMs).
    if (wiped && !support::motionReduced()) {
      // A hair past the leaving cards' flight: the chips never land among them (browser chat/transcript.js restoreEmptyState).
      QTimer::singleShot(support::motionMs(chatClearWaitMs()), this, [this] {
        // A turn may have started while the wipe played.
        if (transcriptHasCards()) return;
        cmp.suggest->show();
        scrollToBottom();
      });
    } else {
      cmp.suggest->show();
    }
    scrollToBottom();
  }

  void ChatDock::trimCards(int keep) {
    QList<int> cards;   // layout indices, oldest first
    for (int i = 0; i < log.transcriptLayout->count(); ++i) {
      const QWidget* w = log.transcriptLayout->itemAt(i)->widget();
      if (w && w != cmp.suggest && w != pendingCard) cards << i;
    }
    // Backwards so the indices stay valid.
    for (int n = int(cards.size()) - qMax(0, keep) - 1; n >= 0; --n) retireCard(log.transcriptLayout, cards[n], scroll, window());
  }

  // The empty state and the bottom stretch don't count.
  bool ChatDock::transcriptHasCards() const {
    for (int i = 0; i < log.transcriptLayout->count(); ++i) {
      QLayoutItem* item = log.transcriptLayout->itemAt(i);
      QWidget* w = item ? item->widget() : nullptr;
      if (w && w != cmp.suggest && !w->isHidden()) return true;
    }
    return false;
  }
}  // namespace stencil::gui
