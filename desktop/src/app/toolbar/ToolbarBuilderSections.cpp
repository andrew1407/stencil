#include "MainWindow.hpp"
#include "windowSheets.hpp"
#include "CanvasWidget.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarMetrics.hpp"
#include "pageFitCore.hpp"
#include "../../support/control/reveal/controlReveal.hpp"   // section buttons come and go as sand
#include "../../support/modal/imageAnchor.hpp"
#include "../../support/tip/altPeek.hpp"
#include "../../support/skinPrefs.hpp"

#include <QLabel>

// MainWindow's toolbar assembly: the named tool sections.

namespace stencil::gui {

  // Colour comes from the theme sheet (QLabel#sectionLabel) so it re-themes on a swap. 9.5px as
  // points (QSS px is whole); QSS has no letter-spacing, so the font carries the 0.8px.
  void styleSectionCaption(QLabel* label) {
    const QString title = label->property("sectionTitle").toString();
    const bool aqua = support::isAqua(), vice = support::isVice();   // vice: heavy lower case at 12px (ground.css)
    label->setText(aqua || vice ? title : title.toUpper());   // vice lowers its case in the sheet, at display
    label->setStyleSheet(vice ? support::viceSectionLabelSheet(12 * 72.0 / label->logicalDpiY())
                              : support::sectionLabelSheet((aqua ? 11 : 9.5) * 72.0 / label->logicalDpiY()));
    QFont caps = label->font();
    caps.setLetterSpacing(QFont::AbsoluteSpacing, aqua ? 0 : vice ? 0.24 : 0.8);
    label->setFont(caps);
  }

  QWidget* ToolbarBuilder::makeToolSection(const QString& title, const QList<QAction*>& actions,
                                       const QList<QWidget*>& extras,
                                       const QList<QWidget*>& leading) {
    auto* section = new QWidget(&w);
    auto* col = new QVBoxLayout(section);
    // 4px sides, not 6: fourteen clusters is a lot of width; top/bottom are the browser's .ctrl-
    // section padding.
    col->setContentsMargins(4, 4, 4, 4);
    // The browser's .ctrl-section-label: 4px padding + 4px margin under the text (css/layout/controlRows.css).
    col->setSpacing(8);
    auto* label = new QLabel(section);
    label->setObjectName("sectionLabel");
    label->setProperty("sectionTitle", title);
    styleSectionCaption(label);
    label->setAlignment(Qt::AlignLeft);   // left-aligned header, matching the browser sections
    // Fixed, or the QVBoxLayout hands spare height to the caption and pushes the controls down.
    label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    col->addWidget(label);
    auto* rowWidget = new QWidget(section);
    // One row height across every section so inputs and icons share a baseline.
    rowWidget->setMinimumHeight(TOOL_ROW_H);
    // A disabled widget receives no mouse events, so the row carries the browser's `cursor: not-
    // allowed` for its children (eventFilter swaps it).
    rowWidget->setMouseTracking(true);
    rowWidget->setProperty("toolRow", true);
    auto* row = new QHBoxLayout(rowWidget);
    row->setContentsMargins(0, 0, 0, 0);
    // The browser's .ctrl-section-row gap is 8px; 5 matches its rhythm after Qt's button padding
    // and keeps the third row out of QToolBar's "»" at 1200px.
    row->setSpacing(5);
    // One popover wiring (Alt-peek / dblclick / right-click), shared by the action loop and
    // leading widgets like Open Image.
    const auto wirePopover = [this](QToolButton* btn, QAction* a) {
      if (!a || !w.pop.dialogActions.contains(a)) return;
      w.pop.buttons.insert(btn, a);
      btn->setProperty(support::ALT_PEEK_TARGET_PROPERTY, true);
      btn->setContextMenuPolicy(Qt::CustomContextMenu);
      QObject::connect(btn, &QToolButton::customContextMenuRequested, &w, [this, a, btn] {
        if (!a->isEnabled()) return;   // a disabled icon opens nothing — mini window included
        if (w.pop.clickTimer) w.pop.clickTimer->stop();
        w.pop.peekAction.clear();   // a deliberate open is sticky — Alt release keeps it
        w.parts.popoverGestures.stopLingerPoll();         // a lingering window's poll must not close THIS open
        w.pop.anchor = btn;
        a->trigger();
      });
    };
    for (QWidget* widget : leading) {
      if (!widget) { qWarning("makeToolSection(%s): null leading widget skipped", qPrintable(title)); continue; }
      if (auto* tb = qobject_cast<QToolButton*>(widget); tb && tb->defaultAction()) {
        tb->setProperty("toolSection", title);
        wirePopover(tb, tb->defaultAction());
      }
      widget->setParent(rowWidget);
      row->addWidget(widget, 0, Qt::AlignVCenter);
    }
    for (QAction* a : actions) {
      // A section naming an action its row has not created yet must not take the app down.
      if (!a) { qWarning("makeToolSection(%s): null action skipped", qPrintable(title)); continue; }
      auto* btn = new QToolButton(rowWidget);
      btn->setProperty("toolSection", title);   // which cluster it belongs to (see styleDangerToolButtons)
      btn->setDefaultAction(a);   // reflects the action's icon / tooltip / enabled / checked state
      btn->setToolButtonStyle(Qt::ToolButtonIconOnly);
      btn->setAutoRaise(true);
      btn->setIconSize(QSize(TOOL_ICON, TOOL_ICON));
      // A standalone QToolButton does not auto-hide with its action, so mirror visibility for the
      // gated ones.
      btn->setVisible(a->isVisible());
      QObject::connect(a, &QAction::changed, btn, [this, a, btn] {
        // Arrivals ride the sand, a leaving icon goes at once (refreshActions' swapShown twin); a
        // no-change costs nothing.
        const bool show = sectionButtonVisible(a, btn);
        revealControls(btn, show, /*dust=*/show);
        btn->setCursor(a->isEnabled() ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
      });
      btn->setCursor(a->isEnabled() ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
      // The Open pair's icon half: modal/imageAnchor.hpp reads it by name, as the browser
      // reads #open-image-btn.
      if (a == w.acts.openAnother) btn->setObjectName(QLatin1String(OPEN_ANOTHER_BTN_NAME));
      if (a == w.acts.crop) w.tools.cropBtn = btn;
      if (a == w.acts.startDraw) {
        w.tools.startDrawBtn = btn;   // styled accent while a draw session is active
        // The browser's #draw-toggle: label beside the icon (iconText() is the short
        // "Start"/"Stop"). Width pinned later by refreshActions, once icons and padding exist.
        btn->setObjectName("drawFaceBtn");   // theme.cpp: the pair's larger word
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        btn->setIconSize(QSize(TOOL_ICON + FACE_ICON_GAP, TOOL_ICON));   // see FACE_ICON_GAP
      }
      // The event filter owns click/dblclick; right-click arrives here.
      wirePopover(btn, a);
      row->addWidget(btn, 0, Qt::AlignVCenter);
    }
    for (QWidget* ex : extras) {
      if (!ex) { qWarning("makeToolSection(%s): null widget skipped", qPrintable(title)); continue; }
      // A trailing action button takes the same fill treatment (browser's filled-red .danger).
      if (auto* tb = qobject_cast<QToolButton*>(ex); tb && tb->defaultAction())
        tb->setProperty("toolSection", title);
      ex->setParent(rowWidget);
      row->addWidget(ex, 0, Qt::AlignVCenter);
    }
    // Left-packed under its caption (browser .ctrl-section-row): aligned inside the row, not
    // stretched, so rows with a growing field still hand it the leftover.
    bool grows = false;
    for (int i = 0; i < row->count() && !grows; ++i)
      if (QWidget* widget = row->itemAt(i)->widget())
        grows = (widget->sizePolicy().horizontalPolicy() & QSizePolicy::ExpandFlag) != 0;
    if (!grows) row->setAlignment(Qt::AlignLeft);
    col->addWidget(rowWidget);
    return section;
  }

  // Visible unless the IMAGE cluster is in its empty state: with no image only the labelled Open button shows (browser #image-actions);
  // the Edit row's crop shows in the crop fit only.
  bool ToolbarBuilder::sectionButtonVisible(QAction* act, QToolButton* btn) const {
    if (act && !act->isVisible()) return false;
    if (btn && btn == w.tools.cropBtn) return model::pageFitOf(w.settings.pageFit) == core::PageFit::CROP;
    if (btn && btn->property(NEEDS_IMAGE_PROPERTY).toBool())
      return w.canvas && w.canvas->hasImage();
    return true;
  }
}  // namespace stencil::gui

