#pragma once
#include <functional>
#include <utility>

class QAction;
class QString;

namespace stencil::gui {

  class MainWindow;
  class ProjectHost;
  class UnitsController;
  struct ContextMenuParts;
  struct Settings;
  struct WindowActions;
  struct WindowParts;

  // Builds the menu bar from the window's actions: File, Edit, Data, View, Project, Help.
  class MenuBuilder {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ContextMenuParts* ctxMenu = nullptr;
      WindowParts* parts = nullptr;
      ProjectHost* projectHost = nullptr;
      Settings* settings = nullptr;
      UnitsController* units = nullptr;
      std::function<void(const Settings&, bool persist)> applySettings;
      std::function<void()> persistSettings;
      std::function<void()> scheduleAutosave;
      std::function<void(QAction*, const QString&)> setActionTip;
    };
    MenuBuilder(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    void buildMenus();
    // File ▸ Autosave, View ▸ Use System Menu Bar and Project ▸ Open In Targets…: the desktop-only
    // switches the browser's Visuals has no row for, placed into the menus buildMenus() made.
    void addDesktopSwitches();
    // Puts the bar where settings.nativeMenuBar says once it changes, with View ▸ Use System Menu Bar
    // in step. Live where Qt moves a shown bar; elsewhere on a relaunch, which `asked` offers.
    void placeMenuBar(bool asked);
    // Whether Qt moves this platform's shown bar; unset, the platform answers. A suite reaches the relaunch offer
    // through it, since the offscreen platform moves every bar live.
    std::function<bool()> barMovesLive;

   private:
    // buildMenus' runs, left to right along the bar; then each menu notes the row a command came from.
    void buildFileEditMenus();
    void buildDataMenu();
    void buildViewMenu();
    void buildProjectHelpMenus();
    void noteMenuRows();
    void offerRelaunch();
    MainWindow& w;
    Hooks hooks;
    bool relaunchOffered = false;   // one question at a time, however often the row changes
    // The placement last asked for, and where the bar is: a relaunch-only platform keeps it until then.
    // Both start at Settings' default, which buildMenus places before the stored settings load.
    bool placedFor = true;
    bool barNative = true;
  };

}  // namespace stencil::gui
