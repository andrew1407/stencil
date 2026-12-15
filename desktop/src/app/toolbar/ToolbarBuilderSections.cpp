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
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QLabel>
#include "../../support/sheets/solidBorders.hpp"

// MainWindow's toolbar assembly: the named tool sections.

namespace stencil::gui {

  // Colour from the theme sheet (QLabel#sectionLabel), re-themed on a swap, unless the section has its own `sectionColor`.
  // 9.5px as points (QSS px is whole); QSS has no letter-spacing, so the font carries the 0.8px.
  void styleSectionCaption(QLabel* label) {
    const QString title = label->property("sectionTitle").toString();
    const support::SkinLookStrategy::CaptionLook look = support::skinLook().captionLook();
    label->setTextFormat(Qt::PlainText);   // a section the user named is shown as typed, never as markup
    label->setText(look.upper ? title.toUpper() : title);   // a heavy face lowers its case in the sheet, at display
    const double pt = look.px * 72.0 / label->logicalDpiY();
    const QString own = label->property("sectionColor").toString();
    label->setStyleSheet(stencil::support::solidSheet(support::sectionCaptionSheet(pt, look.heavy, look.weight, own)));
    QFont caps = label->font();
    caps.setLetterSpacing(QFont::AbsoluteSpacing, look.spacing);
    caps.setCapitalization(look.lower ? QFont::AllLowercase : QFont::MixedCase);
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
    for (QWidget* widget : leading) {
      if (!widget) { qWarning("makeToolSection(%s): null leading widget skipped", qPrintable(title)); continue; }
      if (auto* tb = qobject_cast<QToolButton*>(widget); tb && tb->defaultAction()) {
        tb->setProperty("toolSection", title);
        wireSectionPopover(tb, tb->defaultAction());
      }
      widget->setParent(rowWidget);
      row->addWidget(widget, 0, Qt::AlignVCenter);
    }
    for (QAction* a : actions) {
      // A section naming an action its row has not created yet must not take the app down.
      if (!a) { qWarning("makeToolSection(%s): null action skipped", qPrintable(title)); continue; }
      row->addWidget(makeSectionButton(a, title, rowWidget), 0, Qt::AlignVCenter);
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

  QToolButton* ToolbarBuilder::makeSectionButton(QAction* a, const QString& title, QWidget* rowWidget) {
    auto* btn = new QToolButton(rowWidget);
    btn->setProperty("toolSection", title);   // which cluster it belongs to (see styleDangerToolButtons)
    dressActionButton(btn, a);   // the default action reflects its icon / tooltip / enabled / checked state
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
    if (a == hooks.acts->openAnother) btn->setObjectName(QLatin1String(OPEN_ANOTHER_BTN_NAME));
    if (a == hooks.acts->crop) hooks.tools->cropBtn = btn;
    if (a == hooks.acts->startDraw) {
      hooks.tools->startDrawBtn = btn;   // styled accent while a draw session is active
      // The browser's #draw-toggle: label beside the icon (iconText() is the short
      // "Start"/"Stop"). Width pinned later by refreshActions, once icons and padding exist.
      btn->setObjectName("drawFaceBtn");   // theme.cpp: the pair's larger word
      btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
      btn->setIconSize(QSize(TOOL_ICON + FACE_ICON_GAP, TOOL_ICON));   // see FACE_ICON_GAP
    }
    // The event filter owns click/dblclick; right-click arrives here.
    wireSectionPopover(btn, a);
    return btn;
  }

  void ToolbarBuilder::wireSectionPopover(QToolButton* btn, QAction* a) {
    if (!a || !hooks.parts->popover.getDialogActions().contains(a)) return;
    hooks.parts->popover.addButton(btn, a);
    btn->setProperty(support::ALT_PEEK_TARGET_PROPERTY, true);
    btn->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(btn, &QToolButton::customContextMenuRequested, &w, [this, a, btn] {
      if (!a->isEnabled()) return;   // a disabled icon opens nothing — mini window included
      hooks.parts->popover.openSticky(btn, a);
    });
  }

  // Visible unless the IMAGE cluster is in its empty state: with no image only the labelled Open button shows (browser #image-actions);
  // the Edit row's crop shows in the crop fit only.
  bool ToolbarBuilder::sectionButtonVisible(QAction* act, QToolButton* btn) const {
    if (act && !act->isVisible()) return false;
    if (btn && btn == hooks.tools->cropBtn) return model::pageFitOf(hooks.settings->pageFit) == core::PageFit::CROP;
    if (btn && btn->property(NEEDS_IMAGE_PROPERTY).toBool())
      return hooks.canvas() && hooks.canvas()->hasImage();
    return true;
  }
}  // namespace stencil::gui

