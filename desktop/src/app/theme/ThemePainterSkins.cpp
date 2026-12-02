// The skins' words (browser js/ui/skin/session.js + adopt.js): one skin at a time, on and off. The word stores its
// look as the user's own (webcore: still and Gray, aqua: Sliding and Blue, retrowave: Neon, Neon-drawn, Violet and
// dark); a SkinShow is what one skin differs in. The picture an empty editor gets is ThemePainterSkinScene.cpp's.
#include "MainWindow.hpp"
#include "ThemePainterParts.hpp"
#include "ToolbarBuilder.hpp"
#include "CanvasWidget.hpp"
#include "ConnectDialog.hpp"
#include "fileStore.hpp"
#include "SiblingWindows.hpp"
#include "SharedState.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/dust/ThemeSwapOverlay.hpp"
#include "theme.hpp"
#include "../../support/skin/skinAppliers.hpp"
#include "../../support/skin/skinDefaults.hpp"
#include "../../support/aqua/table.hpp"
#include "../../support/aqua/wallpaper.hpp"
#include "../../support/retrowave/scene.hpp"
#include "../../support/retrowave/geometry.hpp"
#include "../../support/webcore/image.hpp"
#include "../../support/webcore/rules.hpp"

#include <QApplication>
#include <QLabel>
#include <QToolButton>
#include <utility>

namespace stencil::gui {

  namespace {
    // A hovered autoRaise button draws QIcon::Active, which under webcore carries the menu
    // row's halo (iconSet.cpp); the browser's toolbar glyph never wears one.
    void holdAutoRaise(QWidget* root, bool isSkinOn) {
      for (QToolButton* b : root->findChildren<QToolButton*>()) {
        if (isSkinOn && b->autoRaise()) { b->setProperty("wcAutoRaise", true); b->setAutoRaise(false); }
        else if (!isSkinOn && b->property("wcAutoRaise").toBool()) { b->setAutoRaise(true); b->setProperty("wcAutoRaise", {}); }
      }
    }

    // The show on now, so the next one can shed it without a restyle of its own.
    const SkinShow*& wornShow() { static const SkinShow* show = nullptr; return show; }
    // What the word's look replaced, given back by an off in the same process (browser adopt.js).
    struct Replaced { const SkinShow* show; QString motionMode; QString drawing; QString accent; std::optional<QString> themeMode; };
    std::optional<Replaced>& replaced() { static std::optional<Replaced> r; return r; }
  }  // namespace

  void ThemePainter::wearWebcore(bool isOn) { holdAutoRaise(&w, isOn); }

  bool ThemePainter::toggleWebcore(bool entered) {
    const support::SkinLook& look = support::skinLook(support::Skin::WEBCORE);
    static const SkinShow show{support::Skin::WEBCORE, QLatin1String("webcore"), look.motionMode, look.drawing, look.accent, look.theme,
                               &support::applyWebcoreLook,
                               [] { return support::webcoreConfig().projectName; },
                               &support::paintWebcoreImage, &support::wordLines, &ThemePainter::wearWebcore};
    return toggleSkin(show, entered);
  }

  bool ThemePainter::toggleAqua(bool entered) {
    const support::SkinLook& look = support::skinLook(support::Skin::AQUA);
    static const SkinShow show{support::Skin::AQUA, QLatin1String("aqua"), look.motionMode, look.drawing, look.accent, look.theme,
                               &support::applyAquaLook,
                               [] { return support::aquaConfig().projectName; },
                               &support::paintAquaImage, &support::aquaWordLines, nullptr};
    return toggleSkin(show, entered);
  }

  bool ThemePainter::toggleRetrowave(bool entered) {
    const support::SkinLook& look = support::skinLook(support::Skin::RETROWAVE);
    static const SkinShow show{support::Skin::RETROWAVE, QLatin1String("retrowave"), look.motionMode, look.drawing, look.accent,
                               look.theme, &support::applyRetrowaveLook,
                               [] { return support::retrowaveConfig().projectName; },
                               &support::paintRetrowaveImage, &support::retrowaveWordLines, nullptr,
                               support::retrowaveConfig().sceneVersion};
    return toggleSkin(show, entered);
  }

  void ThemePainter::restoreSkin() {
    if (std::exchange(support::skinRestored(), true)) return;   // a later window follows the process's skin
    const QString name = fileStore::loadSkin();
    if (name == QLatin1String("webcore")) toggleWebcore(/*entered=*/false);
    else if (name == QLatin1String("aqua")) toggleAqua(/*entered=*/false);
    else if (name == QLatin1String("retrowave")) toggleRetrowave(/*entered=*/false);
  }

  // One skin at a time: the one on is shed without a restyle of its own, the new look's covers both.
  // `entered` (the word) stores the skin's look as the user's and opens the scene; a relaunch wears what is stored.
  bool ThemePainter::toggleSkin(const SkinShow& show, bool entered) {
    const QList<QPointer<ThemeSwapOverlay>> flood = entered ? floodFromMark() : QList<QPointer<ThemeSwapOverlay>>{};
    const bool isOn = support::skin() != show.skin;
    if (!isOn) shedSkin(show);
    else {
      if (wornShow() && support::skin() == wornShow()->skin) shedSkin(*wornShow());
      support::setSkin(show.skin);
      show.applyLook(true);
      if (show.wear) (this->*show.wear)(true);
      wornShow() = &show;
      if (entered) adoptSkinLook(show);
      else replaced().reset();   // a relaunch has nothing to give back
    }
    dressWindows(isOn);
    fileStore::saveSkin(isOn ? QString(show.name) : QString());
    if (isOn && entered && !w.canvas->hasImage()) settleSkinScene(show);
    for (const QPointer<ThemeSwapOverlay>& fx : flood) if (fx) fx->start();
    return isOn;
  }

  // browser session.js dressed(): a skin put on or taken off by the user floods the window out of the header mark,
  // its accent and theme riding that one flood; registered as the wipe in flight, so the restyles under it add none.
  QList<QPointer<ThemeSwapOverlay>> ThemePainter::floodFromMark() {
    if (support::motionReduced() || w.painted.swapping() || !w.isVisible()) return {};
    QWidget* mark = w.tools.logoBtn;
    const QPoint origin = mark && mark->isVisible() ? mark->mapTo(&w, mark->rect().center()) : QPoint(-1, -1);
    const Palette old = themePalette(w.painted.dark, w.painted.accent);
    QList<QPointer<ThemeSwapOverlay>> wipes = ThemeSwapOverlay::captureWindows(&w, origin, old.accent, old.textKey, w.painted.dark);
    w.painted.wipe = wipes.value(0);
    return wipes;
  }

  // The stored switches back in force, the look and the window's own share undone, what the word's
  // look replaced given back; no restyle.
  void ThemePainter::shedSkin(const SkinShow& show) {
    support::setSkin(support::Skin::DEFAULT);
    support::clearMotionOverride();
    show.applyLook(false);
    if (show.wear) (this->*show.wear)(false);
    wornShow() = nullptr;
    giveBackSkinLook(show);
  }

  // The skin is the process's: every open window dresses, this one last, as the app sheet ends on it.
  void ThemePainter::dressWindows(bool isOn) {
    for (MainWindow* other : SiblingWindows::windows())
      if (other != &w) other->parts.theme.dressWindow(isOn);
    dressWindow(isOn);
    restyleConnectionRows();
  }

  // One window's share: the faces re-measured, the full restyle, and every per-widget sheet rebuilt
  // with it (applyTheme re-issues them; off, the stored switches and theme are back in force).
  void ThemePainter::dressWindow(bool isOn) {
    unpinFaceWidths();
    for (QLabel* caption : w.findChildren<QLabel*>(QStringLiteral("sectionLabel"))) styleSectionCaption(caption);
    w.painted.done = false;
    if (isOn) w.applyTheme();
    else w.applySettings(w.settings, /*persist=*/false);
    w.refreshActions();
  }

  // The Start/Stop and Line/Rect faces are pinned to their widest word (MainWindowRefresh.cpp),
  // measured in the face that was on: a new one has to measure again or the pair sits off-centre.
  void ThemePainter::unpinFaceWidths() {
    for (QToolButton* b : {w.tools.startDrawBtn, w.tools.drawModeBtn})
      if (b) { b->setMinimumWidth(0); b->setMaximumWidth(QWIDGETSIZE_MAX); }
  }

  // The word's look made the user's settings, saved as any pick is; what it replaced is kept for an off.
  void ThemePainter::adoptSkinLook(const SkinShow& show) {
    Settings next = w.settings;
    replaced() = Replaced{&show, next.motionMode, next.drawingAnimations, next.accentColor, std::nullopt};
    next.motionMode = show.motionMode;
    if (show.drawing) next.drawingAnimations = *show.drawing;
    next.accentColor = show.accent;
    // browser adopt.js: a skin naming a face wears it, and gives back the mode it replaced.
    if (!show.theme.isEmpty() && paintingDark() != (show.theme == QLatin1String("dark"))) {
      replaced()->themeMode = next.themeMode;
      next.themeMode = show.theme;
      support::clearForcedDark();
    }
    w.applySettings(next, /*persist=*/true);
  }

  // Each part of the look the user left alone goes back to what it replaced; a pick of theirs stands.
  void ThemePainter::giveBackSkinLook(const SkinShow& show) {
    std::optional<Replaced> was = std::exchange(replaced(), std::nullopt);
    if (!was || was->show != &show) return;
    Settings next = w.settings;
    if (next.motionMode == show.motionMode) next.motionMode = was->motionMode;
    if (show.drawing && next.drawingAnimations == *show.drawing) next.drawingAnimations = was->drawing;
    if (next.accentColor == show.accent) next.accentColor = was->accent;
    if (was->themeMode && next.themeMode == show.theme) next.themeMode = *was->themeMode;
    w.settings = next;
    if (!w.projectHost.incognito) SharedState::instance().saveSettings(next, &w);
  }

  // The connections window's rows are built from the palette when it opens, outside applyTheme.
  void ThemePainter::restyleConnectionRows() {
    for (QWidget* top : QApplication::topLevelWidgets()) {
      QList<ConnectDialog*> open = top->findChildren<ConnectDialog*>();
      if (auto* d = qobject_cast<ConnectDialog*>(top)) open << d;
      for (ConnectDialog* d : open) d->restyleRows();
    }
  }

}  // namespace stencil::gui
