// MainWindow construction, phase 3 of 4: panel shimmer, toasts, overlays, the page-format + zoom
// combos. Order is pinned; see WindowAssembly.cpp.
#include "MainWindow.hpp"
#include "windowSheets.hpp"
#include "WindowAssembly.hpp"
#include "DropHintFold.hpp"
#include "CanvasWidget.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "CanvasTooltip.hpp"
#include "DataExportController.hpp"
#include "DropZonesOverlay.hpp"
#include "IncognitoOverlay.hpp"
#include "pageSizeCombo.hpp"   // fillPageSizeCombo
#include "Notifications.hpp"
#include "ProjectDragZones.hpp"
#include "RemoteSession.hpp"
#include "RemoteSyncController.hpp"
#include "SearchCombo.hpp"
#include "ShimmerOverlay.hpp"
#include "ChatDock.hpp"
#include "tipContent.hpp"
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QLineEdit>
#include <QPainter>

namespace stencil::gui {

  namespace {
    // Browser #coord-status (text-overflow: ellipsis): the readout shortens with its column and never
    // widens it. The hints claim no width; the text paints elided into the box.
    class CoordStatusLabel : public QLabel {
     public:
      using QLabel::QLabel;
      QSize sizeHint() const override { return {0, QLabel::sizeHint().height()}; }
      QSize minimumSizeHint() const override { return {0, QLabel::minimumSizeHint().height()}; }

     protected:
      void paintEvent(QPaintEvent* e) override {
        QFrame::paintEvent(e);
        QPainter p(this);
        const QRect r = contentsRect().marginsRemoved(QMargins(margin(), margin(), margin(), margin()));
        p.setPen(palette().color(foregroundRole()));
        p.drawText(r, static_cast<int>(alignment()), fontMetrics().elidedText(text(), Qt::ElideRight, r.width()));
      }
    };
  }  // namespace

  void WindowAssembly::installPanelShimmers() {
    for (QAbstractButton* b : w.chatDock->findChildren<QAbstractButton*>())
      installHoverShimmer(b);
    // Per-row on the points table + lines list (item-view rows are not widgets), matching the
    // browser's coord-panel shimmer.
    for (QAbstractButton* b : w.selPanel->findChildren<QAbstractButton*>()) installHoverShimmer(b);
    for (QAbstractItemView* v : w.selPanel->findChildren<QAbstractItemView*>()) installRowShimmer(v);
    for (QAbstractButton* b : w.selectedLineBar->findChildren<QAbstractButton*>())
      installHoverShimmer(b);
    for (QComboBox* c : w.selectedLineBar->findChildren<QComboBox*>()) installHoverShimmer(c);
    for (QAbstractSpinBox* s : w.selectedLineBar->findChildren<QAbstractSpinBox*>())
      installHoverShimmer(s);
  }

  void WindowAssembly::setupOverlaysAndStatus() {
    // Parented to the window, not the viewport: DisintegrateOverlay raises itself over the
    // viewport and painted over a toast there (browser: #notify-balloon is position:fixed).
    w.notify = new Notifications(&w);
    // Created before the sync controller, which composes it; it builds its ConnectionManager on first use.
    w.remote.session = new RemoteSession(&w, w.notify);
    QObject::connect(w.remote.session, &RemoteSession::linkedServerForgotten, &w, [this] {
      if (w.remoteSync) w.remoteSync->stopRemotePoll();
    });
    w.dataExport = std::make_unique<DataExportController>(
        &w, w.canvas, w.notify, &w.settings,
        [this] { return w.projectHost.projectBaseName(); },
        [this] { return w.currentLayoutMeta(); });
    w.dataExport->refused = [this] { return !w.viewerRefusal(true).isEmpty(); };
    // Mirrors the browser's body.incognito-mode outline/badge.
    w.overlays.incognito = new IncognitoOverlay(w.scroll->viewport());
    // Hosted by the WINDOW, not the viewport: the browser's #global-drop-overlay covers the
    // whole page, so no dock can move the painted split off the window midline.
    w.overlays.dropZones = new DropZonesOverlay(&w);
    // Accent lands in the theme apply below (QPalette::Highlight is the OS selection blue).
    // The projects list's drag-out zones cover the page as well (browser .project-dropzones).
    w.overlays.projectZones = new ProjectDragZones(&w);
    w.overlays.tooltip = new CanvasTooltip(&w);

    // browser #coord-status sits between .canvas-viewport and .drop-hint; empty off-canvas, hidden
    // in fullscreen.
    w.status = new CoordStatusLabel(QString(), w.editor->centralWidget());   // cursor readout only — blank until one hovers the canvas
    w.status->setObjectName("coordStatus");
    w.status->setAttribute(Qt::WA_StyledBackground, true);
    static_cast<QVBoxLayout*>(w.tools.canvasFoot->layout())->insertWidget(0, w.status);
  }

  void WindowAssembly::setupPageAndZoomControls() {
    // Items carry the canonical value as data (pageSizeValue()); labels are re-rendered by
    // applyUnitToPageCombo(). SearchComboBox is the port of enhanceSelect({ search: true }).
    w.units.pageSize = new SearchComboBox(&w);
    fillPageSizeCombo(w.units.pageSize, /*includeCustom=*/true);
    w.units.pageSize->setToolTip("Page size");
    // As wide as its longest label in the current unit and skin font, re-measured on a relabel (user report:
    // "a3 (11.69 × 16.54)" was cut at a fixed 11 characters); the narrow layout wraps the row instead.
    w.units.pageSize->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    // The themed preset list every other selector opens (browser: the zoom menu is an .accent-dd).
    w.zoom = new SearchComboBox(&w, /*searchable=*/false);
    w.zoom->setObjectName(QStringLiteral("zoomCombo"));
    w.zoom->addItems({"10%", "25%", "50%", "75%", "100%", "125%", "150%", "200%", "300%", "400%", "500%", "800%", "1600%", "3200%"});
    setTipBase(w.zoom, "Zoom %");   // browser #zoom-input: greyed with nothing to zoom
    setTipReason(w.zoom, "Load an image to zoom");
    w.zoom->setFixedWidth(62);   // browser #zoom-input: 62px, no arrow, the number centred and bold
    // NoInsert so reflecting a programmatic zoom never appends list items (browser zoom/pan.js
    // setZoom).
    w.zoom->setEditable(true);
    w.zoom->setInsertPolicy(QComboBox::NoInsert);
    w.zoom->setCurrentText("100");
    w.zoom->lineEdit()->setAlignment(Qt::AlignCenter);
    // Open the presets on focus so one control offers typing and picking; guarded by focus reason
    // or it reopens from the just-closed popup and loops.
    w.zoom->lineEdit()->installEventFilter(&w);
  }

  // Drop hint (browser .drop-hint, mainContent.js); the icon is its own label so applyTheme can re-tint it.
  void WindowAssembly::setupDropHint(QWidget* central) {
    // The readout and the hint's slot stand together, unspaced, so the gap above the hint folds inside the slot.
    auto* foot = new QWidget(central);
    foot->setObjectName("canvasFoot");
    w.tools.canvasFoot = foot;
    auto* footLay = new QVBoxLayout(foot);
    footLay->setContentsMargins(0, 0, 0, 0);
    footLay->setSpacing(0);
    w.tools.dropHintSlot = new QWidget(foot);
    w.tools.dropHintSlot->setObjectName("dropHintSlot");
    footLay->addWidget(w.tools.dropHintSlot);
    w.tools.dropHint = new QWidget(w.tools.dropHintSlot);
    w.tools.dropHint->setObjectName("dropHintBar");
    w.tools.dropHint->setAttribute(Qt::WA_StyledBackground, true);
    auto* dropHintLay = new QHBoxLayout(w.tools.dropHint);
    dropHintLay->setContentsMargins(10, 6, 10, 6);
    dropHintLay->setSpacing(6);
    w.tools.dropHintText = new QLabel(w.tools.dropHint);
    w.tools.dropHintText->setObjectName("dropHintLabel");
    w.tools.dropHintText->setTextFormat(Qt::RichText);
    w.tools.dropHintText->setWordWrap(true);   // browser .drop-hint wraps: its one line must not floor the canvas's width
    w.parts.theme.refreshDropHint();
    dropHintLay->addWidget(w.tools.dropHintText, 1);
    w.centralLayout->addWidget(foot);
    w.tools.dropHintFold = new DropHintFold(w.tools.dropHint, w.tools.dropHintText, w.tools.dropHintSlot,
                                            [this] { return w.canvas && w.canvas->hasImage(); });
  }

}  // namespace stencil::gui
