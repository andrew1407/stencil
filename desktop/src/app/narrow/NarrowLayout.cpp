// NarrowLayout's step: read off the window's width on every resize, published as the window's flags
// for the sheet (qss/app/narrow.qss), and handed to the toolbar row, the panel and the chat. Browser
// twin: css/animations/responsive.css, whose @media steps the viewport's width decides.
#include "NarrowLayout.hpp"
#include "ChatDock.hpp"
#include "SelectionPanel.hpp"
#include "../../support/control/WrapRow.hpp"

#include <QEvent>
#include <QKeyEvent>
#include <QMainWindow>
#include <QToolBar>
#include <QVariantAnimation>
#include <algorithm>

namespace stencil::gui {

  namespace {
    // Browser responsive.css ≤680 `.controls { gap: 4px }` with `.ctrl-section + .ctrl-section::before`
    // gone: the section rule takes no width, and the gap either side of it is half the 4px.
    constexpr int TIGHT_SECTION_GAP = 2;

    // The step at `width` while a drag holds `from`: it moves only once the width is `band` px past a step's
    // edge, toward the side it is moving (WidthStep runs WIDE..SMALL, wide to narrow).
    support::WidthStep heldStep(support::WidthStep from, int width, int band) {
      const support::WidthStep exact = support::widthStepFor(width);
      if (exact > from) return std::max(from, support::widthStepFor(width + band));
      if (exact < from) return std::min(from, support::widthStepFor(width - band));
      return from;
    }
  }  // namespace

  NarrowLayout::NarrowLayout(const Widgets& widgets, Hooks hooks) : ui(widgets), hooks(std::move(hooks)) {
    if (ui.window) ui.window->installEventFilter(this);
    if (ui.chat) ui.chat->installEventFilter(this);
    settleTimer.setSingleShot(true);
    settleTimer.setInterval(RESIZE_SETTLE_MS);
    connect(&settleTimer, &QTimer::timeout, this, [this] { refresh(); });
    if (!ui.panel) return;
    // Rows coming or a tab switch regrow an open stacked panel, as the browser's card grows with its rows.
    connect(ui.panel, &SelectionPanel::contentHeightChanged, this, [this] { growToRows(); });
  }

  NarrowLayout::~NarrowLayout() {
    if (foldAnim) foldAnim->stop();
    delete scrim.data();
  }

  bool NarrowLayout::chatModal() const {
    return ui.chat && (current == support::WidthStep::PHONE || current == support::WidthStep::SMALL);
  }

  void NarrowLayout::refresh() { reread(false); }

  void NarrowLayout::reread(bool held) {
    if (!ui.window) return;
    const bool fs = hooks.fullscreen && hooks.fullscreen();
    const int width = ui.window->width();
    const support::WidthStep to = fs     ? support::WidthStep::WIDE
                                  : held ? heldStep(current, width, RESIZE_BAND)
                                         : support::widthStepFor(width);
    if (to != current) apply(to);
    else if (chatFormed && ui.chat && ui.chat->isVisible()) formChatModal();
  }

  void NarrowLayout::settleWide() {
    if (current != support::WidthStep::WIDE) apply(support::WidthStep::WIDE);
  }

  void NarrowLayout::apply(support::WidthStep to) {
    current = to;
    if (support::setWidthStep(ui.window, to)) support::repolishTree(ui.window);
    applyToolbar(to == support::WidthStep::PHONE || to == support::WidthStep::SMALL);
    stackPanel(to != support::WidthStep::WIDE);
    if (hooks.squeezeChat) hooks.squeezeChat(to != support::WidthStep::WIDE);
    if (!chatModal()) releaseChatModal();
    else if (ui.chat && ui.chat->isVisible()) {
      if (hooks.dropChatPopover) hooks.dropChatPopover();
      formChatModal();
    }
  }

  void NarrowLayout::applyToolbar(bool tight) {
    WrapRow* row = wrapRowIn(ui.toolRow);
    if (!row) return;
    static const int wideGap = row->getFlow()->horizontalGap();
    row->getFlow()->setHorizontalGap(tight ? TIGHT_SECTION_GAP : wideGap);
    for (QWidget* sep : row->findChildren<QWidget*>(QStringLiteral("toolWrapSep"), Qt::FindDirectChildrenOnly))
      sep->setFixedWidth(tight ? 0 : 1);
    row->remeasure();
  }

  bool NarrowLayout::eventFilter(QObject* obj, QEvent* event) {
    const QEvent::Type t = event->type();
    if (obj == ui.window && (t == QEvent::Resize || t == QEvent::Move)) {
      if (t == QEvent::Resize) {
        // The first resize after a rest reads exactly; the ones following it inside RESIZE_SETTLE_MS are a drag.
        const bool held = settleTimer.isActive();
        settleTimer.start();
        reread(held);
      }
      else if (chatFormed && ui.chat && ui.chat->isVisible()) ui.chat->setGeometry(chatModalRect());
      if (scrim && scrim->isVisible()) scrim->setGeometry(ui.window->rect());
    } else if (obj == ui.chat && (t == QEvent::Show || t == QEvent::Hide)) {
      syncScrim();
    } else if (obj == ui.chat && chatFormed && (t == QEvent::ShortcutOverride || t == QEvent::KeyPress) &&
               static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape &&
               static_cast<QKeyEvent*>(event)->modifiers() == Qt::NoModifier) {
      // The modal takes Escape as a dialog does (chat/panel/openState.js phoneModal). Claimed as a key, not a
      // shortcut: the window's Deselect owns Esc too, and two shortcuts on one key in a window fire neither.
      event->accept();
      if (t == QEvent::KeyPress && hooks.closeChat) hooks.closeChat();
      return true;
    } else if (obj == scrim && t == QEvent::MouseButtonPress) {
      if (hooks.closeChat) hooks.closeChat();
      return true;
    }
    return QObject::eventFilter(obj, event);
  }

}  // namespace stencil::gui
