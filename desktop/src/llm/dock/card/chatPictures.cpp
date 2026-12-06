#include "chatPictures.hpp"
#include "chatCards.hpp"
#include "chatDockShared.hpp"
#include "chatWidgets.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QScrollArea>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    constexpr int PLACE_EDGE = 64;   // px, a place still waiting on its bytes
  }  // namespace

  void remeasureChatCard(QWidget* inCard) {
    QWidget* card = inCard ? inCard->parentWidget() : nullptr;
    QWidget* transcript = card ? card->parentWidget() : nullptr;
    QWidget* viewport = transcript ? transcript->parentWidget() : nullptr;
    if (transcript) applyChatBubbleWidths(transcript, qobject_cast<QScrollArea*>(viewport ? viewport->parentWidget() : nullptr));
  }

  QList<QPointer<QLabel>> addPicturePlaces(QWidget* card, int count, bool above) {
    QList<QPointer<QLabel>> out;
    auto* lay = card ? qobject_cast<QVBoxLayout*>(card->layout()) : nullptr;
    if (!lay || count <= 0) return out;
    auto* row = new QHBoxLayout;
    row->setSpacing(6);
    if (above) row->addStretch(1);
    for (int i = 0; i < count; ++i) {
      auto* place = makePlainLabel(QStringLiteral("…"), card);
      place->setObjectName(QStringLiteral("chatPicturePlace"));
      place->setAlignment(Qt::AlignCenter);
      place->setFixedSize(PLACE_EDGE, PLACE_EDGE);
      applyMutedText(place);
      row->addWidget(place);
      out << place;
    }
    if (!above) row->addStretch(1);
    if (above) lay->insertLayout(0, row);
    else lay->addLayout(row);
    if (!out.isEmpty()) remeasureChatCard(out.first());
    return out;
  }

  void fillPicturePlace(QLabel* place, const QImage& img) {
    if (!place || img.isNull()) return;
    place->setMinimumSize(0, 0);
    place->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    place->setText(QString());
    place->setPixmap(QPixmap::fromImage(
        img.scaled(chatdock::THUMB_EDGE, chatdock::THUMB_EDGE, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    place->setProperty("chatPicture", true);
    new HoverPreview(place, img, QString());
    remeasureChatCard(place);
  }

  void emptyPicturePlace(QLabel* place, const QString& why) {
    if (!place) return;
    place->setMinimumSize(0, 0);
    place->setMaximumSize(chatdock::THUMB_EDGE, QWIDGETSIZE_MAX);
    place->setWordWrap(true);
    place->setText(why);
    place->setToolTip(why);
    place->setProperty("chatPictureGone", true);
    remeasureChatCard(place);
  }

}  // namespace stencil::gui
