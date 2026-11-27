#pragma once
// A paired host's pictures on a transcript card (contracts/pair/pair-contract.md §6c): a row of places, each
// filled as the dock shows a message's images once its bytes arrive, or left empty saying why.
// Browser twin: a row's thumbnails in browser/js/ui/chat/transcript.js.
#include <QImage>
#include <QList>
#include <QPointer>
#include <QString>

class QLabel;
class QWidget;

namespace stencil::gui {

  // `count` places on `card`: above its words on a message, below them on an answer.
  QList<QPointer<QLabel>> addPicturePlaces(QWidget* card, int count, bool above);
  void fillPicturePlace(QLabel* place, const QImage& img);
  void emptyPicturePlace(QLabel* place, const QString& why);

}  // namespace stencil::gui
