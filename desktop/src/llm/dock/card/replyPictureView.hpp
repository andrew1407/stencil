#pragma once
// One reply picture, or a clip's frame on show, drawn at its bubble's width with its aspect kept (llm-chat.md §14).
// Browser twin: the picture's <img> / <video> in browser/js/ui/chat/row/pictureActions.js.
#include <QImage>
#include <QPixmap>
#include <QWidget>

namespace stencil::gui {

  // The scaled copy is made once per width and frame. The hint follows the card's cap, or a MinimumExpanding card
  // would reserve a stale height.
  class ReplyPictureView : public QWidget {
   public:
    ReplyPictureView(const QImage& img, QWidget* card);
    // A clip's next frame; a new size re-measures the card.
    void setImage(const QImage& img);
    const QImage& getImage() const { return image; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool eventFilter(QObject* watched, QEvent* e) override;

   protected:
    void paintEvent(QPaintEvent*) override;

   private:
    int hintWidth() const;

    QImage image;
    QPixmap scaled;
    QSize scaledFor;   // the device-pixel size `scaled` was made for; empty = none yet
    int hinted = 0;
  };

}  // namespace stencil::gui
