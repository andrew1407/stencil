// NarrowLayout's step: read off the window's width on every resize, published as the window's flags
// for the sheet (qss/app/narrow.qss), and handed to the toolbar row, the panel and the chat. Browser
// twin: css/animations/responsive.css, whose @media steps the viewport's width decides.
#include "NarrowLayout.hpp"
#include "ChatDock.hpp"
#include "SelectionPanel.hpp"
#include "../../support/control/WrapRow.hpp"

#include <QEvent>
#include <QMainWindow>
#include <QToolBar>
#include <QVariantAnimation>

namespace stencil::gui {

  namespace {
    // Browser responsive.css ≤680 `.controls { gap: 4px }` with `.ctrl-section + .ctrl-section::before`
    // gone: the section rule takes no width, and the gap either side of it is half the 4px.
    constexpr int TIGHT_SECTION_GAP = 2;
  }  // namespace

  NarrowLayout::NarrowLayout(const Widgets& widgets, Hooks hooks) : ui(widgets), hooks(std::move(hooks)) {
    if (ui.window) ui.window->installEventFilter(this);
    if (ui.chat) ui.chat->installEventFilter(this);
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

  void NarrowLayout::refresh() {
    if (!ui.window) return;
    const bool fs = hooks.fullscreen && hooks.fullscreen();
    const support::WidthStep to = fs ? support::WidthStep::WIDE : support::widthStepFor(ui.window->width());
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
      if (t == QEvent::Resize) refresh();
      else if (chatFormed && ui.chat && ui.chat->isVisible()) ui.chat->setGeometry(chatModalRect());
      if (scrim && scrim->isVisible()) scrim->setGeometry(ui.window->rect());
    } else if (obj == ui.chat && (t == QEvent::Show || t == QEvent::Hide)) {
      syncScrim();
    } else if (obj == scrim && t == QEvent::MouseButtonPress) {
      if (hooks.closeChat) hooks.closeChat();
      return true;
    }
    return QObject::eventFilter(obj, event);
  }

}  // namespace stencil::gui
