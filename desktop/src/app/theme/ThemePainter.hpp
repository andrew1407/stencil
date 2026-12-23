#pragma once
#include <QColor>
#include <QPixmap>
#include <QPointer>
#include <QString>
#include <QTemporaryDir>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class QAction;
class QDialog;
class QMainWindow;
class QScrollArea;
class QToolButton;
class QMenu;
namespace stencil::support { enum class Skin; }

namespace stencil::gui {

  struct Palette;

  class ThemeSwapOverlay;

  class CanvasWidget;
  class ChatDock;
  class ChatDockHost;
  class ChatSessionController;
  class ConsoleHost;
  class DockChrome;
  class ExportMenus;
  class FullscreenMode;
  class MainWindow;
  class Notifications;
  class PopoverController;
  class ProjectHost;
  class ProjectNameBar;
  class ProjectTitleController;
  class SelectedLineBar;
  class SelectionPanel;
  class SourceOpener;
  class StyleControls;
  class UnitsController;
  struct ContextMenuParts;
  struct HotkeyTable;
  struct PaintedTheme;
  struct Settings;
  struct SkinShow;
  struct ToolbarControls;
  struct WindowActions;
  struct WindowOverlays;

  // Paints the chosen look onto the window's own chrome: the accent preview and pick, the action
  // and toolbar icons, the danger and toggle faces, the image-info line, and the session skins.
  class ThemePainter {
   public:
    struct Hooks {
      WindowActions* acts = nullptr;
      ContextMenuParts* ctxMenu = nullptr;
      HotkeyTable* keys = nullptr;
      ProjectNameBar* nameBar = nullptr;
      PaintedTheme* painted = nullptr;
      ProjectHost* projectHost = nullptr;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      UnitsController* units = nullptr;
      ChatDockHost* chatDockHost = nullptr;
      FullscreenMode* fullscreen = nullptr;
      PopoverController* popover = nullptr;
      SourceOpener* sourceOpener = nullptr;
      StyleControls* styleControls = nullptr;
      WindowOverlays* overlays = nullptr;
      ConsoleHost* console = nullptr;
      DockChrome* dockChrome = nullptr;
      ExportMenus* exportMenus = nullptr;
      std::function<bool()> tearingDown;
      std::function<QMainWindow*()> editor;
      std::function<SelectionPanel*()> selPanel;
      std::function<SelectedLineBar*()> selectedLineBar;
      std::function<ChatDock*()> chatDock;
      std::function<ChatSessionController*()> chatSession;
      std::function<Notifications*()> notify;
      std::function<QWidget*(QAction*)> buttonForAction;
      std::function<CanvasWidget*()> canvas;
      std::function<QScrollArea*()> scroll;
      std::function<ProjectTitleController*()> projectTitle;
      std::function<void(const QString& mode, bool asUndoStep)> applyImageFilter;
      std::function<void(const Settings&, bool persist)> applySettings;
      std::function<void(bool keyed)> applyTheme;
      std::function<int(QDialog&, QAction* opener)> execMaybePopover;
      std::function<void()> fitToWindow;
      std::function<void()> playImageArrival;   // a fresh picture assembles in the motion in force
      std::function<void()> positionOverlayArrows;
      std::function<void()> refreshActions;
      std::function<QColor(QAction*, const QColor& normal, const QToolButton* btn)> toolButtonIconColor;
      std::function<void(QToolButton*, const QColor&)> updateColorSwatch;
      std::function<void(bool isOn)> dressSiblings;   // every other open window wears the skin's change
    };
    ThemePainter(MainWindow& w, Hooks hooks) : w(w), hooks(std::move(hooks)) {}

    // The theme pass (ThemePainterPaint.cpp); keyed: the palette pass only when its look moved.
    void paint(bool keyed = false);

    // The skins' words (ThemePainterSkins.cpp): the state the skin is left in. `entered` false wears
    // the skin over the stored settings, adopting nothing and opening no picture (a relaunch).
    bool toggleSkin(support::Skin skin, bool entered = true);   // DEFAULT has no word: false
    bool toggleWebcore(bool entered = true);
    bool toggleAqua(bool entered = true);
    bool toggleRetrowave(bool entered = true);
    bool toggleVice(bool entered = true);
    bool toggleDestiny(bool entered = true);
    bool toggleCreed(bool entered = true);
    bool togglePlayStencil(bool entered = true);
    bool toggleFeelStencil(bool entered = true);
    // The skin on at the last quit, back on the process's first window.
    void restoreSkin();
    void dressMoved();   // the look a sync gave this window (support/look/LookRooms.hpp)
    void dressWindow(bool on);   // this window's share of a skin change, which every open window dresses
    void syncImageInfoDockHeight();
    QPixmap makeLogoPixmap(int size) const;
    void openAccentPicker();
    // The logo click: the next preset, wrapping; a custom colour goes back to the default.
    void cycleAccentPreset();
    void remarkAccentPopover();
    // Browser twin accentController.previewAccent: instant repaint, no wipe, no persist.
    void previewAccent(const QString& key);
    void endAccentPreview();
    void commitAccent(const QString& key);   // a pick: apply + persist; the popover is the caller's
    void settleAccentPreview() { accentPreviewActive = false; }   // a commit elsewhere keeps what the preview shows
    void sizeViewToggles();
    void refreshDropHint();
    void restyleImageSizeInfo();
    void styleActionIcons(bool dark, const QColor& iconColor);
    // Its passes (ThemePainterIcons.cpp): one action's glyph, registered by name (`danger` keeps the red fill), and
    // the editing and view/project actions' glyphs.
    void setActionIcon(QAction* a, const char* name, const QColor& ink, bool danger = false);
    void styleEditActionIcons(const QColor& iconColor);
    void styleViewActionIcons(bool dark, const QColor& iconColor);
    void styleDangerToolButtons();
    void syncDrawToggleFace(bool drawing, bool animate);
    void syncDrawModeFace(bool rect, bool animate);
    // macOS menu-bar icons follow the SYSTEM appearance, not our theme.
    void retintMenuIconsForSystem(bool appDark, const QColor& appIconColor);
    // True while that retint is in force: the shared actions wear the system's ink, not the app's.
    bool menuIconsRetinted() const;
    // A menu drawn in the app's theme: its shared actions take the app's ink until restoreMenuInk().
    void appInkFor(QMenu& menu);
    void restoreMenuInk();
    void restyleContextToggles(const QColor& textColor);
    // The part of a theme pass a settings change moves with the palette standing (paint keyed).
    void restyleSettingsLook(const Palette& pal, const QColor& iconCol);

    QString accentPreviewSaved;
    bool accentPreviewActive = false;

    void toggleTheme();
    // The theme applyTheme paints: a forced one (a skin's, or the lens's photograph), else the
    // stored mode resolved.
    bool paintingDark() const;
    // Dragged, the theme switch is a lens previewing the other theme (ThemePainterLens.cpp).
    void installThemeLens();
    // The window as the other theme paints it, the theme on screen left as it is.
    QPixmap otherThemeShot();

   private:
    QPoint wipeOrigin(bool themeFlipped);   // paint()'s wipe origin, and its restyle of the owned widgets
    void restyleParts(const Palette& pal, bool dark);
    static const std::vector<SkinShow>& skinShows();
    bool toggleShow(const SkinShow& show, bool entered);
    // The window photographed before a skin goes on or off, to flood the new one out of the header mark (empty: none).
    QList<QPointer<ThemeSwapOverlay>> floodFromMark();
    void shedSkin(const SkinShow& show);
    void dressWindows(bool on);
    void wearWebcore(bool on);
    void adoptSkinLook(const SkinShow& show);
    void giveBackSkinLook(const SkinShow& show);
    void restyleConnectionRows();
    void unpinFaceWidths();
    bool openSkinProject(const QString& name, const QString& onlyId = QString());
    void settleSkinScene(const SkinShow& show);
    void skinScene(const SkinShow& show);
    void openLens(const QPoint& global);
    // `done` runs once the circle has closed (at once with no lens up).
    void closeLens(std::function<void()> done = {});
    bool isLensAllowed() const;
    QString lensKey() const;
    void primeLens();

    MainWindow& w;
    Hooks hooks;
    QPointer<QWidget> lens;
    QPixmap primed;      // the other theme photographed at idle, ahead of a drag
    QString primedKey;   // the theme, accent and size it was taken in
    std::unique_ptr<QTemporaryDir> glyphDir;   // the context toggles' QSS glyphs, removed with the window
  };

}  // namespace stencil::gui
