#include "chatMoreMenu.hpp"

#include "../../support/icon/iconSet.hpp"
#include "menuIconColumn.hpp"
#include "../../support/modal/modalChrome.hpp"

#include <QMenu>

namespace stencil::gui {

  namespace {
    constexpr int MORE_GLYPH = 14;   // browser icon('image'|'swap'|'gear', { size: 14 })
  }

  ChatMoreActions buildChatMoreMenu(QMenu& menu, bool withClear) {
    ChatMoreActions actions;
    actions.attach = menu.addAction(QStringLiteral("Add image"));
    if (withClear) actions.clear = menu.addAction(QStringLiteral("Clear history"));
    actions.swapSides = menu.addAction(QStringLiteral("Swap message sides"));
    actions.settings = menu.addAction(QStringLiteral("Settings"));
    actions.settings->setObjectName(QStringLiteral("chatMoreSettings"));
    return actions;
  }

  void padChatMoreMenu(QMenu& menu) {
    compactIconMenu(menu, CHAT_MORE_ROWS);
  }

  void restyleChatMoreMenu(const ChatMoreActions& actions, const QColor& ink) {
    if (actions.attach) actions.attach->setIcon(themedIcon("image", ink, MORE_GLYPH));
    if (actions.clear) actions.clear->setIcon(themedIcon("trash", ink, MORE_GLYPH));
    if (actions.swapSides) actions.swapSides->setIcon(themedIcon("swap", ink, MORE_GLYPH));
    if (actions.settings) actions.settings->setIcon(themedIcon("gear", ink, MORE_GLYPH));
  }

  QIcon chatSendIcon(bool busy, const Palette& pal, int px) {
    const bool neon = pal.neon.isValid();
    QIcon icon = themedIcon(busy ? "stop" : "send", neon ? pal.neon : pal.onAccent, px);
    if (!neon) return icon;
    const QIcon dead = themedIcon("send", pal.disabledText, px);
    for (const QSize& size : dead.availableSizes()) icon.addPixmap(dead.pixmap(size), QIcon::Disabled);
    return icon;
  }

  bool confirmClearChat(QWidget* parent) {
    ConfirmSpec spec;   // browser llm/chat/session.js CLEAR_CHAT_QUESTION / CLEAR_CHAT_CONFIRM
    spec.title = QStringLiteral("Clear chat");
    spec.message = QStringLiteral("Clear this conversation? Its chat history will be deleted.");
    spec.confirmIcon = QStringLiteral("trash");
    spec.danger = true;
    return confirmModal(parent, spec);
  }

}  // namespace stencil::gui
