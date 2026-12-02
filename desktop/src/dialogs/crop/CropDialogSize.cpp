// The crop dialog's size line as two fields: a committed width drives the height by the page
// aspect (and back), each clamped to [1, the biggest box that fits the picture]. Browser twin:
// ui/cropSize/fields.js over core/parse/cropSize.js.
#include "CropDialog.hpp"
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QSignalBlocker>
#include <QSpinBox>
#include <algorithm>
#include <cmath>

namespace stencil::gui {

  void CropPreview::setCropSide(bool height, double value) {
    const core::CropRect max = maxCrop();
    if (!(max.width > 0) || !std::isfinite(value)) return;
    const double v = std::min(std::max(value, 1.0), height ? max.height : max.width);
    const double w = height ? v * aspect : v;
    const double h = w / aspect;
    const double cx = cropBox.x + cropBox.width * 0.5;
    const double cy = cropBox.y + cropBox.height * 0.5;
    cropBox = core::moveCropClamped({cx - w * 0.5, cy - h * 0.5, w, h}, 0, 0, iw, ih);
    settleRect();
    emit cropChanged();
  }

  QWidget* CropDialog::buildSizeRow() {
    auto* row = new QWidget(this);
    row->setObjectName(QStringLiteral("cropDims"));
    auto* box = new QHBoxLayout(row);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(6);
    const auto field = [this, row](const QString& tip) {
      auto* f = new QSpinBox(row);
      f->setRange(1, 1);
      f->setKeyboardTracking(false);   // valueChanged on Enter, focus-out or a step, never mid-typing
      f->setMinimumWidth(72);   // browser #crop-size-w: 72px, its number centred
      f->setAlignment(Qt::AlignCenter);
      f->setToolTip(tip);
      f->installEventFilter(this);
      return f;
    };
    sizeW = field(tr("Crop width in pixels — the height follows the page aspect"));
    sizeH = field(tr("Crop height in pixels — the width follows the page aspect"));
    sizeOrient = new QLabel(row);
    box->addStretch(1);
    box->addWidget(sizeW);
    box->addWidget(new QLabel(QStringLiteral("×"), row));
    box->addWidget(sizeH);
    box->addWidget(sizeOrient);
    box->addStretch(1);
    connect(sizeW, &QSpinBox::valueChanged, this, [this](int v) { preview->setCropSide(false, v); });
    connect(sizeH, &QSpinBox::valueChanged, this, [this](int v) { preview->setCropSide(true, v); });
    return row;
  }

  void CropDialog::syncSize() {
    const core::CropRect r = preview->cropRect();
    const core::CropRect max = preview->maxCrop();
    const QSignalBlocker bw(sizeW);
    const QSignalBlocker bh(sizeH);
    sizeW->setRange(1, std::max(1, int(std::lround(max.width))));
    sizeH->setRange(1, std::max(1, int(std::lround(max.height))));
    sizeW->setValue(int(std::lround(r.width)));
    sizeH->setValue(int(std::lround(r.height)));
    sizeOrient->setText(tr("px · %1").arg(preview->getAlbum() ? tr("Album (landscape)") : tr("Portrait")));
  }

  // QAbstractSpinBox passes Enter on after committing, which would press the default Apply Crop.
  bool CropDialog::eventFilter(QObject* watched, QEvent* event) {
    if ((watched == sizeW || watched == sizeH) && event->type() == QEvent::KeyPress) {
      const int key = static_cast<QKeyEvent*>(event)->key();
      if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        static_cast<QSpinBox*>(watched)->interpretText();
        static_cast<QSpinBox*>(watched)->selectAll();
        return true;
      }
    }
    return QDialog::eventFilter(watched, event);
  }

}
