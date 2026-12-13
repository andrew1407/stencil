#include "replyPictureView.hpp"
#include "chatPictures.hpp"

#include <QEvent>
#include <QLayout>
#include <QPainter>

namespace stencil::gui {

  namespace {
    constexpr int MIN_WIDTH = 48;     // px
    constexpr int LOOSE_WIDTH = 240;  // px, before the bubble pass has capped its card
  }  // namespace

  ReplyPictureView::ReplyPictureView(const QImage& img, QWidget* card) : QWidget(card), image(img) {
    setObjectName(QStringLiteral("chatReplyPicture"));
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
    card->installEventFilter(this);
  }

  void ReplyPictureView::setImage(const QImage& img) {
    const bool resized = img.size() != image.size();
    image = img;
    scaledFor = QSize();
    if (resized) {
      updateGeometry();
      remeasureChatCard(this);
    }
    update();
  }

  int ReplyPictureView::heightForWidth(int w) const {
    return image.width() > 0 ? qRound(double(w) * image.height() / image.width()) : 0;
  }

  QSize ReplyPictureView::sizeHint() const { return {hintWidth(), heightForWidth(hintWidth())}; }

  QSize ReplyPictureView::minimumSizeHint() const { return {MIN_WIDTH, heightForWidth(MIN_WIDTH)}; }

  bool ReplyPictureView::eventFilter(QObject* watched, QEvent* e) {
    if (watched == parentWidget() && e->type() == QEvent::Resize && hintWidth() != hinted) {
      hinted = hintWidth();
      updateGeometry();
    }
    return false;
  }

  void ReplyPictureView::paintEvent(QPaintEvent*) {
    if (image.isNull()) return;
    const QSize px = size() * devicePixelRatioF();
    // Asked by the widget's size: the aspect-kept copy is a pixel short of it on one side as often as not.
    if (scaledFor != px) {
      scaledFor = px;
      scaled = QPixmap::fromImage(image.scaled(px, Qt::KeepAspectRatio, Qt::SmoothTransformation));
      scaled.setDevicePixelRatio(devicePixelRatioF());
    }
    QPainter(this).drawPixmap(0, 0, scaled);
  }

  int ReplyPictureView::hintWidth() const {
    const QWidget* card = parentWidget();
    if (!card || card->maximumWidth() >= QWIDGETSIZE_MAX || !card->layout()) return LOOSE_WIDTH;
    const QMargins m = card->layout()->contentsMargins();
    return qMax(MIN_WIDTH, card->maximumWidth() - m.left() - m.right());
  }

}  // namespace stencil::gui
