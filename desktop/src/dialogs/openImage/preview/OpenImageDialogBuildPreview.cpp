// The preview column: the picture, the scrub bar riding under it, the frame row and the hint.
#include "OpenImageDialog.hpp"
#include "dialogSheets.hpp"
#include "openImageDialogParts.hpp"
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include "../../../support/sheets/solidBorders.hpp"

namespace stencil::gui {

  void OpenImageDialog::buildPreviewColumn(QVBoxLayout* layout) {
    // Rendered preview image / frame.
    previewLabel = new QLabel(this);
    previewLabel->setAlignment(Qt::AlignCenter);
    previewLabel->setMaximumSize(previewFitBox());
    previewLabel->setFrameShape(QFrame::StyledPanel);
    // Hidden until a preview lands (the browser shows no preview area until there is one).
    previewLabel->setVisible(false);
    // The scrub bar rides UNDER the picture at its exact width, the way a player's
    // progress bar does (browser parity) — whatever is above it sizes it.
    frameSlider = new QSlider(Qt::Horizontal, this);
    makeScrubBar(frameSlider);
    frameSlider->setRange(0, 0);
    // Play/pause rides left of the bar; the two together span the frame.
    scrub.row = new QWidget(this);
    auto* scrubLine = new QHBoxLayout(scrub.row);
    scrubLine->setContentsMargins(0, 0, 0, PREVIEW_COL_GAP);
    scrubLine->setSpacing(6);
    scrub.play = new PlayButton(scrub.row);
    frameSlider->setParent(scrub.row);
    scrubLine->addWidget(scrub.play);
    scrubLine->addWidget(frameSlider, 1);
    scrub.row->setVisible(false);
    connect(scrub.play, &QToolButton::clicked, this, [this] { setScrubPlaying(!scrub.playing); });
    auto* previewCol = new QVBoxLayout;
    previewCol->setContentsMargins(0, 0, 0, 0);
    // No layout spacing: each row carries the gap BELOW it as its own margin, so a row arriving or
    // leaving changes the column by exactly its own height - a layout gap would pop in whole.
    previewCol->setSpacing(0);
    previewLabel->setContentsMargins(0, PREVIEW_COL_GAP, 0, PREVIEW_COL_GAP);
    previewCol->addWidget(previewLabel, 0, Qt::AlignHCenter);
    // The crop stage TAKES THE PICTURE'S PLACE while Crop is on (syncCropStage), a video's frame
    // included - never a second copy below it. The scrub bar stays under whichever of the two is up.
    cropStageHost = new QWidget(this);
    auto* stageBox = new QVBoxLayout(cropStageHost);
    stageBox->setContentsMargins(0, 0, 0, 0);
    stageBox->setSpacing(6);
    cropStageHost->setContentsMargins(0, PREVIEW_COL_GAP, 0, PREVIEW_COL_GAP);
    cropStageHost->setVisible(false);
    previewCol->addWidget(cropStageHost, 0, Qt::AlignHCenter);
    previewCol->addWidget(scrub.row, 0, Qt::AlignHCenter);
    cropDims = new QLabel(this);
    cropDims->setStyleSheet(stencil::support::solidSheet(support::openImageMutedSheet()));
    cropDims->setVisible(false);
    previewCol->addWidget(cropDims, 0, Qt::AlignHCenter);
    auto* previewCenter = new QHBoxLayout;
    previewCenter->addStretch(1);
    previewCenter->addLayout(previewCol);
    previewCenter->addStretch(1);
    layout->addLayout(previewCenter);

    // The frame the scrub lands on, typed or stepped; the slider above is its twin.
    frame = new QSpinBox(this);
    frame->setRange(0, 0);
    frameRow = vsRow(this, tr("Frame"), frame);
    frameRow->setVisible(false);  // shown only for videos
    layout->addWidget(frameRow);

    previewHint = new QLabel(this);
    previewHint->setStyleSheet(stencil::support::solidSheet(support::openImageMutedSheet()));
    previewHint->setWordWrap(true);
    previewHint->setContentsMargins(4, 10, 0, 0);   // browser .oi-status margin: 10px 0 0 4px
    previewHint->setVisible(false);   // an empty hint keeps no line of its own
    layout->addWidget(previewHint);
  }

}
