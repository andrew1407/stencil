#include "linksDialogParts.hpp"
#include "dialogSheets.hpp"
#include "LinksDialog.hpp"
#include "iconSet.hpp"
#include "../../../support/modal/modalChrome.hpp"
#include "../../../support/modal/modalReveal.hpp"
#include "../../../support/skin/SkinLookStrategy.hpp"
#include "../../../support/skinPrefs.hpp"
#include <QPalette>
#include <QCheckBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTimer>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include "../../../support/sheets/solidBorders.hpp"

namespace stencil::gui {


  // Browser modalShell.css: `stencil-links-modal { --vs-label-w: 118px }`.
  static constexpr int LINKS_LABEL_W = 118;
  // The compact popover's body: its 420 cap (browser .modal-popover) less the shell's 1px inset
  // and PAD_X per side.
  static constexpr int LINKS_FIELD_MIN_W = 420 - 2 * (18 + 1);

  // A skin's own key ink (creed: a gold glyph, a pale red cross), drawn in that colour: its glyph art ignores one.
  static QIcon keyIcon(const char* name, support::SkinLookStrategy::Ink role, const QColor& fallback, qreal dpr) {
    const QColor ink = support::skinLook().ink(role, support::skinDark());
    return ink.isValid() ? iconFromMarkup(lineArtMarkup(name), ink, 14, dpr) : themedIcon(name, fallback, 14);
  }

  LinksDialog::LinksDialog(const QString& source, const QString& resource,
                           bool hasImage, const QString& pageSeed,
                           const QString& units, QWidget* parent)
      : QDialog(parent), pageSeed(pageSeed) {
    setWindowTitle("Image links");
    setProperty(support::PLAYS_VIDEO_PROPERTY, true);
    setMinimumWidth(MODAL_WIDTH);
    const QColor txt = palette().color(QPalette::WindowText);
    // Theme muted tone for hint/secondary text (browser --text-muted).
    const QColor muted = palette().color(QPalette::PlaceholderText);

    // Browser linksModal.js parity: the shared modal shell, not framed group boxes.
    ModalChrome chrome = installModalChrome(this, "link", tr("Image links"));
    QVBoxLayout* layout = chrome.body;

    QWidget* linksBox = buildLinksBox(source, resource, txt);
    layout->addWidget(linksBox);
    QTimer::singleShot(0, sourceEdit, [e = sourceEdit] { e->setFocus(); });   // linksModal.js focusOnOpen

    // Add image by URL: preview first, then load the previewed pixels
    auto* addBox = new QWidget(this);
    addBox->setMinimumWidth(LINKS_FIELD_MIN_W);
    auto* addCol = new QVBoxLayout(addBox);
    addCol->setContentsMargins(0, 0, 0, 0);
    addCol->setSpacing(8);
    addCol->addWidget(modalSectionLabel(tr("Add image by URL"), this));
    auto* addForm = new QFormLayout;
    addForm->setContentsMargins(0, 0, 0, 0);
    alignModalForm(addForm, /*growFields=*/true);
    addCol->addLayout(addForm);

    // URL + an inline Preview button (mirrors the browser modal's 👁 Preview).
    urlEdit = new QLineEdit(this);
    urlEdit->setPlaceholderText("https://… (image or video)");
    auto* previewBtn = new QPushButton("Preview", this);
    makeModalCta(previewBtn, "eye");
    previewBtn->setToolTip("Fetch and show the image / first video frame");
    auto* urlRow = new QHBoxLayout;
    urlRow->addWidget(urlEdit, 1);
    urlRow->addWidget(previewBtn);
    addForm->addRow("Image / video URL:", urlRow);

    urlResourceEdit = new QLineEdit(this);
    urlResourceEdit->setPlaceholderText("(optional — page the image is on)");
    addForm->addRow("Resource URL:", urlResourceEdit);

    buildPreviewRows(addForm, muted);

    buildQuickCrop(addForm, units);
    layout->addWidget(addBox);

    wirePreview(previewBtn);

    // With an image loaded, only its links can be edited; with no image, only the
    // add-by-URL loader is offered. Mirrors the browser modal's two modes.
    linksBox->setVisible(hasImage);
    addBox->setVisible(!hasImage);
    layout->addStretch(1);

    // Footer (browser settings-footer): add-by-URL alone gets one. Neither mode has a Cancel/Save
    // pair - edits apply when the dialog closes, however dismissed (browser linksModal parity).
    if (!hasImage)
      addModalFooter(chrome, tr("Downloads bypass page CORS, so any reachable "
                                "image/video URL works."));
  }

  // Only the links live here (browser linksModal parity). Each row is modalRow, the browser .vs-row
  // - so spacing 0, the hairline under each row doing the separating.
  QWidget* LinksDialog::buildLinksBox(const QString& source, const QString& resource, const QColor& txt) {
    auto* linksBox = new QWidget(this);
    linksBox->setMinimumWidth(LINKS_FIELD_MIN_W);   // or the compact shape clips the field
    auto* linksCol = new QVBoxLayout(linksBox);
    linksCol->setContentsMargins(0, 0, 0, 0);
    linksCol->setSpacing(0);

    // One editable link row (Source / Resource): the field plus a compact open-in-browser
    // chip (browser .btn-icon) and a solid danger clear ✕ (browser .links-clear.danger).
    const auto addLinkRow = [&](QLineEdit* edit, const QString& label, const QString& labelTip,
                                const QString& openTip, const QString& clearTip) {
      const auto miniBtn = [](QPushButton* b) {
        b->setProperty("miniChip", true);   // theme.cpp: tight padding, or the glyph clips
        b->setFixedSize(34, 29), b->setIconSize(QSize(14, 14));
      };
      auto* open = new QPushButton(this);
      open->setIcon(keyIcon("external", support::SkinLookStrategy::Ink::OPEN_KEY, txt, devicePixelRatioF()));
      miniBtn(open);
      open->setToolTip(openTip);
      auto* clear = new QPushButton(this);
      clear->setProperty("modalDangerGhost", true);
      clear->setIcon(keyIcon("x", support::SkinLookStrategy::Ink::REMOVE_KEY, QColor("#ffffff"), devicePixelRatioF()));
      miniBtn(clear);
      clear->setToolTip(clearTip);
      connect(open, &QPushButton::clicked, this, [this, edit] { openInBrowser(edit); });
      connect(clear, &QPushButton::clicked, edit, &QLineEdit::clear);
      QWidget* row = modalRow(linksBox, label, linkRow(edit, open, clear), LINKS_LABEL_W);
      row->setToolTip(labelTip);
      linksCol->addWidget(row);
    };
    sourceEdit = new QLineEdit(source, this);
    sourceEdit->setPlaceholderText("(empty — local upload)");
    addLinkRow(sourceEdit, tr("Source"), tr("The image/video’s own URL"),
               "Open source in the default browser", "Remove source link");

    resourceEdit = new QLineEdit(resource, this);
    resourceEdit->setPlaceholderText("(empty)");
    addLinkRow(resourceEdit, tr("Resource"), tr("The web page the image was found on"),
               "Open resource page in the default browser", "Remove resource link");
    return linksBox;
  }

  void LinksDialog::buildPreviewRows(QFormLayout* addForm, const QColor& muted) {
    const QString mutedCss = support::mutedTextSheet(muted);
    previewLabel = new QLabel(this);
    previewLabel->setAlignment(Qt::AlignCenter);
    previewLabel->setMinimumHeight(120);
    previewLabel->setMaximumSize(PREVIEW_MAX_W, PREVIEW_MAX_H);
    previewLabel->setFrameShape(QFrame::StyledPanel);
    // Hidden until a preview lands (openImageDialog parity) — an empty bordered box
    // held a 120px void open in the middle of the dialog.
    previewLabel->setVisible(false);
    addForm->addRow(previewLabel);

    // "Video frame" controls, UNDER the preview like a player's scrubber; hidden until a preview
    // resolves the URL as a video. Slider and spin box stay mirrored on the persistent scrub player.
    frameRow = new QWidget(this);
    auto* frameV = new QVBoxLayout(frameRow);
    frameV->setContentsMargins(0, 0, 0, 0);
    auto* frameH = new QHBoxLayout;
    frameSlider = new QSlider(Qt::Horizontal, frameRow);
    frameSlider->setRange(0, 0);
    frameH->addWidget(frameSlider, 1);
    frameH->addWidget(new QLabel("Frame", frameRow));
    frame = new QSpinBox(frameRow);
    frame->setRange(0, 0);
    frameH->addWidget(frame);
    frameTotal = new QLabel(frameRow);
    frameTotal->setStyleSheet(stencil::support::solidSheet(mutedCss));
    frameH->addWidget(frameTotal);
    frameV->addLayout(frameH);
    usePreview = new QCheckBox("Use the video's preview image instead of a frame", frameRow);
    usePreview->setEnabled(false);  // off + disabled until a preview image is found
    frameV->addWidget(usePreview);
    frameRow->setVisible(false);  // shown only for videos
    addForm->addRow(frameRow);

    previewHint = new QLabel(this);
    previewHint->setStyleSheet(stencil::support::solidSheet(support::mutedHintSheet(muted)));
    previewHint->setWordWrap(true);
    addForm->addRow(previewHint);
  }
}
