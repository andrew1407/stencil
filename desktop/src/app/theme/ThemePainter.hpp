#pragma once
#include <QColor>
#include <QPixmap>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <functional>
#include <optional>
#include <vector>

class QAction;
class QToolButton;
class QMenu;
namespace stencil::support { enum class Skin; }

namespace stencil::gui {

  class ThemeSwapOverlay;

  class MainWindow;
  struct SkinShow;

  // Paints the chosen look onto the window's own chrome: the accent preview and pick, the action
  // and toolbar icons, the danger and toggle faces, the image-info line, and the session skins.
  class ThemePainter {
   public:
    explicit ThemePainter(MainWindow& w) : w(w) {}

    // The skins' words (ThemePainterSkins.cpp): the state the skin is left in. `entered` false wears
    // the skin over the stored settings, adopting nothing and opening no picture (a relaunch).
    bool toggleSkin(support::Skin skin, bool entered = true);   // DEFAULT has no word: false
    bool toggleWebcore(bool entered = true);
    bool toggleAqua(bool entered = true);
    bool toggleRetrowave(bool entered = true);
    bool toggleVice(bool entered = true);
    // The skin on at the last quit, back on the process's first window.
    void restoreSkin();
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
    void sizeViewToggles();
    void refreshDropHint();
    void restyleImageSizeInfo();
    void styleActionIcons(bool dark, const QColor& iconColor);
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
    static const std::vector<SkinShow>& skinShows();
    bool toggleShow(const SkinShow& show, bool entered);
    // The window photographed before a skin goes on or off, to flood the new one out of the header mark (empty: none).
    QList<QPointer<ThemeSwapOverlay>> floodFromMark();
    void shedSkin(const SkinShow& show);
    void dressWindows(bool on);
    void dressWindow(bool on);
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
    QPointer<QWidget> lens;
    QPixmap primed;      // the other theme photographed at idle, ahead of a drag
    QString primedKey;   // the theme, accent and size it was taken in
  };

}  // namespace stencil::gui
