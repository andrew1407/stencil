#pragma once
#include "cropGeometry.hpp"
#include <QDialog>
#include <QImage>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QPushButton;
class QSpinBox;
class QVariantAnimation;

// Image-crop dialog (browser/js/ui/modal/cropModal.js): the full ORIGINAL image under a crop
// rectangle locked to the page aspect, movable and corner-resizable with an
// Landscape/Portrait toggle. exec(), then read cropRect() in original-image pixels. The
// geometry is the shared core (cropGeometry); the chrome is support/modalChrome.
namespace stencil::gui {

  struct ModalChrome;

  // Interactive preview: paints the scaled image + crop overlay and handles the
  // move / corner-resize gestures. All cropBox math is in original-image pixels.
  class CropPreview : public QWidget {
    Q_OBJECT
   public:
    // `autoFitScreen`: the standalone crop editor's elastic stage, asking for the picture fitted
    // into the screen-relative previewFitBox; off for a caller that pins its own box right after.
    CropPreview(const QImage& original, double pageWidthCm, double pageHeightCm,
                const core::CropRect& initial, QWidget* parent = nullptr,
                bool autoFitScreen = true);

    core::CropRect cropRect() const { return cropBox; }
    bool getLandscape() const { return landscape; }
    void setLandscape(bool landscape);  // flips orientation, re-centers the crop
    // A DIFFERENT page picked (not a flip): no reciprocal aspect to carry the old box
    // across, so this is a fresh default at the new aspect — same as a first Crop tick.
    void setPageSize(double pageWidthCm, double pageHeightCm);
    // A typed side (browser twin: core/parse/cropSize.js sizeCropSide): clamped to [1, maxCrop()'s],
    // the other side by the aspect, the centre kept unless the box would leave the picture.
    void setCropSide(bool height, double value);
    core::CropRect maxCrop() const { return core::centeredCrop(iw, ih, aspect); }
    void setFitBox(const QSize& box);         // pinned: a fixed size, the picture fitted into `box`
    void setPreferredBox(const QSize& box);   // elastic: that size is only the hint, any size re-fits
    // Swap the pixels under the box — a scrubbed video frame. The cropBox survives while
    // the dimensions do (every frame of one video shares them); otherwise it re-centres.
    void setOriginal(const QImage& original);
    // Where the scaled picture is actually painted — what a bar under it is sized to.
    QRect paintedRect() const { return imageRect().toRect(); }
    QSize sizeHint() const override;

   signals:
    void cropChanged();  // cropBox or orientation changed (updates the dialog label)

   protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    // Mouse wheel + trackpad pinch (native zoom gesture) grow/shrink the crop from its centre.
    void wheelEvent(QWheelEvent* event) override;
    bool event(QEvent* event) override;

   private:
    core::Point toImage(const QPoint& widgetPos) const;  // display px -> image px
    int cornerAt(const QPoint& widgetPos) const;         // handle hit-test (-1 none)
    QRectF displayRect() const;  // crop cropBox in display (widget) coordinates
    // The picture at the widget's current size: fitted inside the handle inset, centred.
    double viewScale() const;    // display px per image px
    QRectF imageRect() const;
    bool fitInto(const QSize& box);   // the hint for `box`; false (and nothing kept) if degenerate
    void flyRectFrom(const core::CropRect& from);   // the painted box eases there → cropBox
    void settleRect();                               // …or lands on cropBox at once

    QImage original;
    double pageWidthCm;
    double pageHeightCm;
    double aspect;
    bool landscape;
    core::CropRect cropBox;  // original-image pixels — always the real one
    QVariantAnimation* rectAnim = nullptr;   // a flip's flight; paints shownRect meanwhile
    core::CropRect shownRect;
    bool flying = false;
    QSize fitBox;          // the box last asked for, so a size CHANGE re-fits into it too
    QSize hint;            // the picture fitted into fitBox, plus the inset
    bool pinned = false;   // setFitBox's fixed size; else the layout's size re-fits the picture
    int iw = 0, ih = 0;

    // Active gesture.
    enum class Drag { NONE, MOVE, RESIZE };
    Drag drag = Drag::NONE;
    int dragCorner = -1;
    core::Point dragStartImg;
    core::CropRect dragStartRect;
  };

  class CropDialog : public QDialog {
    Q_OBJECT
   public:
    CropDialog(const QImage& original, double pageWidthCm, double pageHeightCm,
               bool landscape, const core::CropRect& initial, QWidget* parent = nullptr);

    core::CropRect cropRect() const;

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;   // Enter in a size field commits it

   private:
    void fitToScreen(const ModalChrome& chrome, const QHBoxLayout* footer, const QSize& image);
    QWidget* buildSizeRow();   // [W] × [H] px · Portrait (browser #crop-dims)
    void syncSize();           // the fields, their max and the orientation word from the preview

    CropPreview* preview = nullptr;
    QPushButton* orientationBtn = nullptr;
    QSpinBox* sizeW = nullptr;
    QSpinBox* sizeH = nullptr;
    QLabel* sizeOrient = nullptr;
  };

}
