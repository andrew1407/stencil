#pragma once
#include <QHash>
#include <QRect>
#include <QString>
#include <functional>

class QAction;
class QDialog;
class QWidget;

namespace stencil::gui {

  class ChatDock;
  class ChatSessionController;
  struct HotkeyTable;
  class Notifications;
  class PopoverController;
  struct Settings;
  struct WindowActions;

  // The settings windows the menus open: Settings, the assistant's own settings, keyboard
  // shortcuts, the Info window and the Open In targets.
  class SettingsDialogs {
   public:
    struct Hooks {
      QWidget* window = nullptr;   // every dialog's parent
      WindowActions* acts = nullptr;
      HotkeyTable* keys = nullptr;
      PopoverController* popover = nullptr;
      const Settings* settings = nullptr;
      std::function<bool()> incognito;
      std::function<ChatDock*()> chatDock;
      std::function<ChatSessionController*()> chat;
      std::function<Notifications*()> notify;
      std::function<void(const Settings&)> applySettings;   // applied and persisted
      std::function<void(const QString& key)> previewAccent;   // "" ends it; a commit settles it
      std::function<void()> settleAccentPreview;
      std::function<int(QDialog&, QAction* opener)> execPopover;
      std::function<void()> refreshActions;
    };
    explicit SettingsDialogs(Hooks hooks) : hooks(std::move(hooks)) {}

    void openSettings();
    void openAssistantSettings();   // a named pair, NOT an overload: taken by address in connect()s
    void openAssistantSettingsFrom(QWidget* anchor, const QRect& anchorRect = QRect());
    void openInfo();
    void openToolbarLook();   // out of the Controls toggle, the top menu it edits; Save applies and persists
    void openShortcuts();
    void openInTargets();   // the browser app URL and Telegram bot Open In… hands off to
    void applyHotkeyOverrides(const QHash<QString, QString>& overrides);

   private:
    Hooks hooks;
  };

}  // namespace stencil::gui
