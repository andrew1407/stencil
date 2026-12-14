// buildMainToolbar()'s second row — the wrapping tool row, in the browser topbar order. Collapses
// with the Controls pill.
#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarMetrics.hpp"
#include "SearchCombo.hpp"
#include "OpenImageButton.hpp"
#include "../../support/modal/imageAnchor.hpp"
#include "../../support/control/WrapRow.hpp"
#include "../../support/uiTimings.hpp"
#include "colorDrag.hpp"
#include "../../support/control/dblReset.hpp"
#include "tipContent.hpp"
#include "DataExportController.hpp"
#include "pageFitCore.hpp"

namespace stencil::gui {

  void ToolbarBuilder::buildToolSectionsRow() {

    // The tool row wraps, so nothing reaches QToolBar's "»".
    auto* tb = hooks.editor()->addToolBar("Main");
    tb->setObjectName("mainToolbar");  // named for QMainWindow::saveState
    tb->setMovable(false);
    tb->setToolButtonStyle(Qt::ToolButtonIconOnly);
    tb->setIconSize(QSize(TOOL_ICON, TOOL_ICON));

    // Blank-background swatch (browser parity), shown only for blank projects; gated in
    // updateProjectTitle.
    hooks.nameBar->blankColorBtn = new QToolButton(&w);
    // updateColorSwatch gives it the same 46×26 chip as the line-colour chip; labelled "Blank" as
    // in the browser.
    hooks.nameBar->blankColorBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    hooks.nameBar->blankColorBtn->setText("Blank");
    hooks.nameBar->blankColorBtn->setToolTip("Blank background color — recolor this blank image (keeps your lines)");
    hooks.nameBar->blankColorBtn->setVisible(false);
    support::wireColorChip(hooks.nameBar->blankColorBtn, [this] { hooks.projectHost->flows.setActiveBlankColor(); },
                           [this] { hooks.projectHost->flows.applyBlankColor(QColor("#ffffff")); });   // a blank's default fill
    support::installColorDrag(hooks.nameBar->blankColorBtn, {[this] { return QColor(hooks.projectHost->docSource.blankColor); },
                                                        [this](const QColor& c) { hooks.projectHost->flows.applyBlankColor(c); }});

    // Dialog icons answer dblclick / right-click with the compact popover; a plain click is
    // deferred one double-click interval because exec() blocks.
    hooks.parts->popover.wireIcons({hooks.acts->open, hooks.acts->openAnother, hooks.acts->openIn, hooks.acts->projects, hooks.acts->connect, hooks.acts->pair, hooks.acts->links,
                               hooks.acts->description, hooks.acts->keywords, hooks.acts->chat, hooks.acts->assistantSettings, hooks.acts->shortcuts,
                               hooks.acts->settings, hooks.acts->info, hooks.acts->script, hooks.acts->console});

    // With no image the cluster is one labelled "Open Image" button; refreshActions swaps in the
    // icon row (browser: #load-image-btn ↔ #open-image-btn).
    hooks.tools->openImageBtn = new OpenImageButton(&w);
    // The pair's empty-state half, named for modal/imageAnchor.hpp (browser #load-image-btn).
    hooks.tools->openImageBtn->setObjectName(QLatin1String(OPEN_IMAGE_BTN_NAME));
    dressActionButton(hooks.tools->openImageBtn, hooks.acts->open, Qt::ToolButtonTextBesideIcon);
    {  // 14px label, matching the browser's #load-image-btn (its default button font).
      QFont f = hooks.tools->openImageBtn->font();
      f.setPixelSize(14);
      hooks.tools->openImageBtn->setFont(f);
    }
    // OpenImageButton centres its own icon+label, so no icon-slot reserve to compensate for.
    hooks.tools->imageSection = makeToolSection("Image",
                                    {hooks.acts->saveImage, hooks.acts->copyImage, hooks.acts->shareImage, hooks.acts->openIn, hooks.acts->openAnother,
                                     hooks.acts->copyProject},
                                    {}, {hooks.tools->openImageBtn});
    addWrapped(tb, hooks.tools->imageSection);
    wireShareButtonMenu();
    addWrappedSeparator(tb);
    // Description, keywords and links all gate on a saved, non-incognito project (updateProjectTitle).
    addWrapped(tb, makeToolSection("Description & attributes", {hooks.acts->description, hooks.acts->keywords, hooks.acts->links}));
    addWrappedSeparator(tb);
    addWrapped(tb, makeToolSection("Projects", {hooks.acts->projects, hooks.acts->saveProjectFile, hooks.acts->openProjectFile, hooks.acts->stencilLiveSync, hooks.acts->deleteProjectFile}));
    addWrappedSeparator(tb);
    hooks.tools->connectionsSection = makeToolSection("Connections & chat", {hooks.acts->connect, hooks.acts->pair, hooks.acts->chat});
    addWrapped(tb, hooks.tools->connectionsSection);
    addWrappedSeparator(tb);
    buildImageFilterControls();
    addWrapped(tb, makeToolSection("Edit",
                                   {hooks.acts->crop, hooks.acts->flipImage, hooks.acts->rotateLeft, hooks.acts->rotateRight, hooks.acts->undo, hooks.acts->redo},
                                   {hooks.nameBar->blankColorBtn}, {hooks.tools->imageFilter, hooks.tools->filterColorBtn, hooks.tools->pageFit, hooks.tools->pageAnchor}));

    buildDrawAndZoomButtons();
    // Draw / Zoom / Settings sit on the rows below: all seven sections need ~1230px, and the
    // browser splits them the same way.
  }

  void ToolbarBuilder::buildImageFilterControls() {
    // Filter combo + tint swatch are built here, wired in buildStyleToolbar; data carries the
    // canonical value.
    hooks.tools->imageFilter = new SearchComboBox(&w, /*searchable=*/false);
    hooks.tools->imageFilter->addItem("No Filter", "none");
    hooks.tools->imageFilter->addItem("B&W", "bw");
    hooks.tools->imageFilter->addItem("Sepia", "sepia");
    hooks.tools->imageFilter->addItem("Invert", "invert");
    hooks.tools->imageFilter->addItem("Contour", "contour");
    hooks.tools->imageFilter->addItem("Tint", "custom");
    // The browser's #image-filter tooltip, composed and kept current by tipContent.
    setTipBase(hooks.tools->imageFilter, "Image Filter");
    setTipHotkey(hooks.tools->imageFilter, hooks.acts->cycleFilter);
    hooks.tools->filterColorBtn = new QToolButton(&w);
    hooks.tools->filterColorBtn->setToolTip("Tint color");
    hooks.updateColorSwatch(hooks.tools->filterColorBtn, hooks.tools->filterColorValue);
    hooks.tools->filterColorBtn->setVisible(false);   // shown only for the "custom" filter
  }

  void ToolbarBuilder::buildDrawAndZoomButtons() {
    // One Start/Stop button (refreshActions swaps its default action, like the browser's #draw-
    // toggle); the toggle is wired in buildStyleToolbar.
    hooks.tools->drawModeBtn = new QToolButton(&w);
    hooks.tools->drawModeBtn->setObjectName("drawFaceBtn");   // theme.cpp: the pair's larger word
    hooks.tools->drawModeBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    hooks.tools->drawModeBtn->setText("Line");
    hooks.tools->drawModeBtn->setAutoRaise(true);
    hooks.tools->drawModeBtn->setIconSize(QSize(TOOL_ICON + FACE_ICON_GAP, TOOL_ICON));
    setTipBase(hooks.tools->drawModeBtn, "Drawing mode: Line (click to switch to Rectangle)");
    setTipReason(hooks.tools->drawModeBtn, "Load an image to switch line / rectangle");   // #draw-mode-toggle
    // Solid accent permanently: no QAction for styleDangerToolButtons to reach, and the browser's
    // #draw-mode-toggle is filled at rest too.
    hooks.tools->drawModeBtn->setProperty("toolFill", QStringLiteral("accent"));
    // The editable percent combo replaces the browser's +/- steppers; Fit follows it, as in the
    // browser.
    hooks.tools->zoomFitBtn = new QToolButton(&w);
    hooks.tools->zoomFitBtn->setProperty("zoomFit", true);
    dressActionButton(hooks.tools->zoomFitBtn, hooks.acts->fit);
  }

  void ToolbarBuilder::dressActionButton(QToolButton* btn, QAction* act, Qt::ToolButtonStyle style) {
    btn->setDefaultAction(act);
    btn->setToolButtonStyle(style);
    btn->setAutoRaise(true);
    btn->setIconSize(QSize(TOOL_ICON, TOOL_ICON));
  }

  // Item data is the PAGE_FIT key the glyph and the settings read; the anchor waits for a place fit.
  void ToolbarBuilder::buildPageFitCombos() {
    auto* fit = new SearchComboBox(&w, /*searchable=*/false);
    for (const QString& key : model::pageFitKeys()) fit->addItem(model::pageFitLabel(key), key);
    setTipBase(fit, "Page fit");
    auto* anchor = new SearchComboBox(&w, /*searchable=*/false);
    for (const QString& key : model::pageAnchorKeys()) anchor->addItem(model::pageAnchorLabel(key), key);
    setTipBase(anchor, "Page anchor");
    anchor->setVisible(false);
    for (SearchComboBox* combo : {fit, anchor}) {
      QObject::connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), &w,
                       [this](int) { hooks.parts->view.onPageFitChanged(); });
    }
    support::setResetDefault(fit, Settings().pageFit);
    support::setResetDefault(anchor, Settings().pageAnchor);
    hooks.tools->pageFit = fit;
    hooks.tools->pageAnchor = anchor;
  }

  // The share button's right-click (browser bindings/controls/shareButton.js): Image › its three
  // variants, then the open project's stencil:// links (app/project/copy/ProjectCopyShare.cpp).
  void ToolbarBuilder::wireShareButtonMenu() {
    // Not buttonForAction(): it finds only a shown button, and the window is not shown yet.
    QToolButton* btn = nullptr;
    for (QToolButton* b : hooks.tools->imageSection->findChildren<QToolButton*>())
      if (b->defaultAction() == hooks.acts->shareImage) btn = b;
    if (!btn) return;
    btn->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(btn, &QToolButton::customContextMenuRequested, &w, [this, btn](const QPoint& at) {
      hooks.projectHost->copy.showShareMenu(btn, btn->mapToGlobal(at),
                                       [this, btn](const QString& variant) { hooks.dataExport()->shareImage(btn, variant); });
    });
  }

}  // namespace stencil::gui
