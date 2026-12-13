// The quick-crop row and the crop's own page-ratio row, with its Custom W×H group.
#include "OpenImageDialog.hpp"
#include "openImageDialogParts.hpp"
#include "../../../support/menu/SearchCombo.hpp"
#include "../../../support/icon/iconSpin.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    // The Landscape / Portrait toggle, hidden until the crop shows it.
    QPushButton* landscapeButton(QWidget* parent) {
      auto* btn = new QPushButton(parent);
      btn->setObjectName(QStringLiteral("cropLandscapeBtn"));   // qss/app/buttons.qss: left, not centred
      btn->setCheckable(true);
      makeModalCta(btn, "swap");
      btn->setToolTip("Swap landscape / portrait — flips the crop orientation");
      btn->setAutoDefault(false);
      // Fixed to its longer face: an auto-width button jumped on every press, since "Landscape" and
      // "Portrait" measure differently (browser twin: openImage.css #open-image-crop-orientation).
      btn->setText(OpenImageDialog::tr("Portrait"));
      const int portraitW = btn->sizeHint().width();
      btn->setText(OpenImageDialog::tr("Landscape"));
      btn->setFixedWidth(std::max(portraitW, btn->sizeHint().width()));
      // Explicit, matching cropDims's own: cropLandscapeDust's guard skips the FIRST call, so the widget
      // must already be hidden going in, not rely on that call to make it so.
      btn->setVisible(false);
      return btn;
    }

    void ratioField(QDoubleSpinBox* s, double value) {
      s->setRange(0.1, 500.0);
      s->setSingleStep(0.1);
      s->setDecimals(1);
      s->setValue(value);
    }

    // The Custom W × H ratio pair, hidden until "custom" is picked.
    QWidget* customRatioGroup(QWidget* parent, QDoubleSpinBox*& w, QDoubleSpinBox*& h) {
      auto* group = new QWidget(parent);
      auto* cg = new QHBoxLayout(group);
      cg->setContentsMargins(0, 0, 0, 0);
      cg->setSpacing(6);
      w = new QDoubleSpinBox(group);
      ratioField(w, 21.0);   // SettingsDialog's own Custom default (page/customW)
      h = new QDoubleSpinBox(group);
      ratioField(h, 29.7);
      // W/H beside their own field (browser twin: openImageMarkup.js .oi-crop-size-field) - a plain
      // RATIO pair, so no unit label rides along either (user report).
      cg->addWidget(new QLabel(QStringLiteral("W"), group));
      cg->addWidget(w, 1);
      cg->addWidget(new QLabel(QStringLiteral("H"), group));
      cg->addWidget(h, 1);
      group->setVisible(false);
      return group;
    }
  }  // namespace

  void OpenImageDialog::buildCropRows(QVBoxLayout* layout) {
    // Quick pre-load crop (mirrors LinksDialog quick-crop) as the browser's Crop .vs-row
    // (#open-image-crop-row). OFF by default; shown once a preview resolves.
    {
      // No tooltip on the box (browser parity): the caption beside it says what it does.
      auto* qc = checkCaptionRow(this, cropPage,
                                 tr("Trim to the page aspect before opening."));
      cropPage->setChecked(false);  // UNCHECKED by default → open the whole image
      cropLandscape = landscapeButton(this);
      qc->addSpacing(8);
      qc->addWidget(cropLandscape);
      quickcropRow = vsRow(this, tr("Crop"), qc);
      quickcropRow->setObjectName(QStringLiteral("oiNoDivider"));
    }
    quickcropRow->setVisible(false);  // shown once a preview succeeds
    layout->addWidget(quickcropRow);

    // The crop's own ASPECT RATIO on its own row (browser #open-image-crop-size-row). Plain ratios
    // beside the project's page: every named ISO page shares one ratio, so the series said nothing.
    {
      auto* sc = new QHBoxLayout;
      sc->setContentsMargins(0, 0, 0, 0);
      sc->setSpacing(8);
      cropPageSize = new SearchComboBox(this, /*searchable=*/false);   // four entries: nothing to search
      cropPageSize->addItem(tr("Page — Default"), QStringLiteral("page"));
      cropPageSize->addItem(tr("1:1 (Square)"), QStringLiteral("1:1"));
      cropPageSize->addItem(tr("2:3"), QStringLiteral("2:3"));
      cropPageSize->addItem(tr("Custom…"), QStringLiteral("custom"));
      cropPageSize->setCurrentIndex(0);   // starts on the project's own page
      cropPageSize->setToolTip("The crop's own aspect ratio");
      sc->addWidget(cropPageSize);   // its own content width (browser twin: .oi-crop-size, never stretched)
      // The W/H pair takes the row's slack, out to the Landscape/Portrait button's own edge above.
      cropSizeCustomGroup = customRatioGroup(this, cropSizeW, cropSizeH);
      sc->addWidget(cropSizeCustomGroup, 1);
      sc->addStretch(0);   // with the pair hidden the room stays blank, never poured into the combo
      cropSizeRow = vsRow(this, tr("Aspect ratio"), sc);
      cropSizeRow->setObjectName(QStringLiteral("oiNoDivider"));
    }
    cropSizeRow->setVisible(false);
    layout->addWidget(cropSizeRow);
    connect(cropPageSize, &QComboBox::currentIndexChanged, this, [this] {
      cropSizeCustomDust(cropPageSize->currentData().toString() == QLatin1String("custom"));
      syncCropPageChoice();
      refitWindowHeight();   // the W/H pair is taller than the combo: unrefitted, it overflowed into a scrollbar
    });
    connect(cropSizeW, &QDoubleSpinBox::valueChanged, this, [this] {
      if (cropPageSize->currentData().toString() == QLatin1String("custom")) syncCropPageChoice();
    });
    connect(cropSizeH, &QDoubleSpinBox::valueChanged, this, [this] {
      if (cropPageSize->currentData().toString() == QLatin1String("custom")) syncCropPageChoice();
    });

    // The page + its read-out only matter while cropping; shown only then (browser parity).
    connect(cropPage, &QCheckBox::toggled, this, &OpenImageDialog::syncQuickcropEnabled);
    // A user press FLIPS the stage already up - never syncQuickcropEnabled's full rebuild, which
    // starts from the PICTURE's own default orientation and would overwrite this signal's state.
    connect(cropLandscape, &QPushButton::toggled, this, [this] {
      cropLandscape->setText(cropLandscape->isChecked() ? tr("Landscape") : tr("Portrait"));
      if (cropStage) cropStage->setLandscape(cropLandscape->isChecked());
      support::spinIconOnce(cropLandscape);   // the press turns the glyph it flips
    });
  }

}
