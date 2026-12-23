// The skins' words (browser js/ui/skin/session.js + adopt.js): one skin at a time, on and off. The word stores its
// look as the user's own (webcore: still and Gray, aqua: Sliding and Blue, retrowave: Neon, Neon-drawn, Violet and
// dark, vice: Neon, Neon-drawn, Pink and dark, destiny: Fire, Particles-drawn, Crimson and dark, creed: Water,
// Particles-drawn, Blue and light, playstencil and feelstencil: Transition, Transition-drawn and light); a SkinShow is
// what one skin differs in. The picture an empty editor gets is ThemePainterSkinScene.cpp's.
#include "MainWindow.hpp"
#include "ThemePainterParts.hpp"
#include "ToolbarBuilder.hpp"
#include "CanvasWidget.hpp"
#include "ConnectDialog.hpp"
#include "fileStore.hpp"
#include "SharedState.hpp"
#include "../../support/look/LookRooms.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/dust/ThemeSwapOverlay.hpp"
#include "../../support/sheets/pinnedSize.hpp"
#include "theme.hpp"
#include "../../support/skin/skinAppliers.hpp"
#include "../../support/skin/skinDefaults.hpp"
#include "../../support/aqua/table.hpp"
#include "../../support/aqua/wallpaper.hpp"
#include "../../support/retrowave/scene.hpp"
#include "../../support/retrowave/geometry.hpp"
#include "../../support/vice/map.hpp"
#include "../../support/destiny/sigil.hpp"
#include "../../support/creed/horizon.hpp"
#include "../../support/playstencil/wave.hpp"
#include "../../support/feelstencil/config.hpp"
#include "../../support/feelstencil/picture.hpp"
#include "../../support/webcore/image.hpp"
#include "../../support/webcore/rules.hpp"

#include <QApplication>
#include <QLabel>
#include <QToolButton>
#include <utility>
#include <vector>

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
    struct Worn { const SkinShow* show = nullptr; };
    const SkinShow*& wornShow() { return support::lookSlot<Worn>().show; }
    // What the word's look replaced, given back by an off in the same process (browser adopt.js).
    struct Replaced { const SkinShow* show; QString motionMode; QString drawing; QString accent; std::optional<QString> themeMode; };
    struct GivenBack { std::optional<Replaced> look; };
    std::optional<Replaced>& replaced() { return support::lookSlot<GivenBack>().look; }
  }  // namespace

  void ThemePainter::wearWebcore(bool isOn) { holdAutoRaise(&w, isOn); }

  // One show per skin word: its look from support::skinLook, the rest what that skin alone brings.
  const std::vector<SkinShow>& ThemePainter::skinShows() {
    static const std::vector<SkinShow> shows = [] {
      const auto show = [](support::Skin skin, decltype(SkinShow::applyLook) applyLook, decltype(SkinShow::projectName) projectName,
                           decltype(SkinShow::paint) paint, decltype(SkinShow::words) words, decltype(SkinShow::wear) wear, int sceneVersion) {
        const support::SkinLook& look = support::skinLook(skin);
        return SkinShow{skin, QLatin1String(support::skinName(skin)), look.motionMode, look.drawing, look.accent, look.theme,
                        applyLook, projectName, paint, words, wear, sceneVersion};
      };
      return std::vector<SkinShow>{
          show(support::Skin::WEBCORE, &support::applyWebcoreLook, [] { return support::webcoreConfig().projectName; },
               &support::paintWebcoreImage, &support::wordLines, &ThemePainter::wearWebcore, 0),
          show(support::Skin::AQUA, &support::applyAquaLook, [] { return support::aquaConfig().projectName; },
               &support::paintAquaImage, &support::aquaWordLines, nullptr, 0),
          show(support::Skin::RETROWAVE, &support::applyRetrowaveLook, [] { return support::retrowaveConfig().projectName; },
               &support::paintRetrowaveImage, &support::retrowaveWordLines, nullptr, support::retrowaveConfig().sceneVersion),
          show(support::Skin::VICE, &support::applyViceLook, [] { return support::viceConfig().projectName; },
               &support::paintViceImage, &support::viceWordLines, nullptr, support::viceConfig().sceneVersion),
          show(support::Skin::DESTINY, &support::applyDestinyLook, [] { return support::destinyConfig().projectName; },
               &support::paintDestinyImage, &support::destinyWordLines, nullptr, support::destinyConfig().sceneVersion),
          show(support::Skin::CREED, &support::applyCreedLook, [] { return support::creedConfig().projectName; },
               &support::paintCreedImage, &support::creedWordLines, nullptr, support::creedConfig().sceneVersion),
          show(support::Skin::PLAYSTENCIL, &support::applyPlayStencilLook, [] { return support::playStencilConfig().projectName; },
               &support::paintPlayStencilImage, &support::playStencilWordLines, nullptr, support::playStencilConfig().sceneVersion),
          show(support::Skin::FEELSTENCIL, &support::applyFeelStencilLook, [] { return support::feelStencilConfig().projectName; },
               &support::paintFeelStencilImage, &support::feelStencilWordLines, nullptr, support::feelStencilConfig().sceneVersion)};
    }();
    return shows;
  }

  bool ThemePainter::toggleSkin(support::Skin skin, bool entered) {
    for (const SkinShow& show : skinShows())
      if (show.skin == skin) return toggleShow(show, entered);
    return false;   // DEFAULT has no word
  }
  bool ThemePainter::toggleWebcore(bool entered) { return toggleSkin(support::Skin::WEBCORE, entered); }
  bool ThemePainter::toggleAqua(bool entered) { return toggleSkin(support::Skin::AQUA, entered); }
  bool ThemePainter::toggleRetrowave(bool entered) { return toggleSkin(support::Skin::RETROWAVE, entered); }
  bool ThemePainter::toggleVice(bool entered) { return toggleSkin(support::Skin::VICE, entered); }
  bool ThemePainter::toggleDestiny(bool entered) { return toggleSkin(support::Skin::DESTINY, entered); }
  bool ThemePainter::toggleCreed(bool entered) { return toggleSkin(support::Skin::CREED, entered); }
  bool ThemePainter::togglePlayStencil(bool entered) { return toggleSkin(support::Skin::PLAYSTENCIL, entered); }
  bool ThemePainter::toggleFeelStencil(bool entered) { return toggleSkin(support::Skin::FEELSTENCIL, entered); }

  void ThemePainter::restoreSkin() {
    if (std::exchange(support::skinRestored(), true)) return;   // a later window follows the process's skin
    // no skin, or a word none has: the table and its configs stay unread
    if (const auto skin = support::skinNamed(fileStore::loadSkin())) toggleSkin(*skin, /*entered=*/false);
  }

  // One skin at a time: the one on is shed without a restyle of its own, the new look's covers both.
  // `entered` (the word) stores the skin's look as the user's and opens the scene; a relaunch wears what is stored.
  bool ThemePainter::toggleShow(const SkinShow& show, bool entered) {
    const support::LookScope worn(&w);
    support::LookRooms::own(&w, hooks.projectHost->incognito);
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
    if (isOn && entered && !hooks.canvas()->hasImage()) settleSkinScene(show);
    for (const QPointer<ThemeSwapOverlay>& fx : flood) if (fx) fx->start();
    return isOn;
  }

  // browser session.js dressed(): the user's skin change floods the window out of the header mark, accent and theme riding
  // it; it is the wipe in flight, so the restyles under it add none. It plays the motion the change lands on (None drops it).
  QList<QPointer<ThemeSwapOverlay>> ThemePainter::floodFromMark() {
    if (support::showMotionReduced() || hooks.painted->swapping() || !w.isVisible()) return {};
    QWidget* mark = hooks.tools->logoBtn;
    const QPoint origin = mark && mark->isVisible() ? mark->mapTo(&w, mark->rect().center()) : QPoint(-1, -1);
    const Palette old = themePalette(hooks.painted->dark, hooks.painted->accent);
    QList<QPointer<ThemeSwapOverlay>> wipes = ThemeSwapOverlay::captureWindows(&w, origin, old.accent, old.textKey, hooks.painted->dark);
    hooks.painted->wipe = wipes.value(0);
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

  // Every open window in this look dresses, this one last, as the app sheet ends on it.
  void ThemePainter::dressWindows(bool isOn) {
    hooks.dressSiblings(isOn);
    dressWindow(isOn);
    restyleConnectionRows();
  }

  void ThemePainter::dressMoved() { const SkinShow* show = wornShow(); wearWebcore(show && show->wear); dressWindow(show != nullptr); }

  // One window's share: the faces re-measured, the full restyle, and every per-widget sheet rebuilt
  // with it (applyTheme re-issues them; off, the stored switches and theme are back in force).
  void ThemePainter::dressWindow(bool isOn) {
    unpinFaceWidths();
    for (QLabel* caption : w.findChildren<QLabel*>(QStringLiteral("sectionLabel"))) styleSectionCaption(caption);
    hooks.painted->done = false;
    hooks.painted->redress = true;
    if (isOn) hooks.applyTheme(false);
    else hooks.applySettings(*hooks.settings, /*persist=*/false);
    hooks.refreshActions();
    support::restorePinnedSizes(&w);
    hooks.chatDockHost->restoreChatFloor();
  }

  // The Start/Stop and Line/Rect faces are pinned to their widest word (ActionGate.cpp),
  // measured in the face that was on: a new one has to measure again or the pair sits off-centre.
  void ThemePainter::unpinFaceWidths() {
    for (QToolButton* b : {hooks.tools->startDrawBtn, hooks.tools->drawModeBtn})
      if (b) { b->setMinimumWidth(0); b->setMaximumWidth(QWIDGETSIZE_MAX); }
  }

  // The word's look made the user's settings, saved as any pick is; what it replaced is kept for an off.
  void ThemePainter::adoptSkinLook(const SkinShow& show) {
    Settings next = *hooks.settings;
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
    hooks.painted->held = true;   // dressWindows' full pass paints the look once (PaintedTheme::held)
    hooks.applySettings(next, /*persist=*/true);
    hooks.painted->held = false;
  }

  // Each part of the look the user left alone goes back to what it replaced; a pick of theirs stands.
  void ThemePainter::giveBackSkinLook(const SkinShow& show) {
    std::optional<Replaced> was = std::exchange(replaced(), std::nullopt);
    if (!was || was->show != &show) return;
    Settings next = *hooks.settings;
    if (next.motionMode == show.motionMode) next.motionMode = was->motionMode;
    if (show.drawing && next.drawingAnimations == *show.drawing) next.drawingAnimations = was->drawing;
    if (next.accentColor == show.accent) next.accentColor = was->accent;
    if (was->themeMode && next.themeMode == show.theme) next.themeMode = *was->themeMode;
    *hooks.settings = next;
    if (!hooks.projectHost->incognito) SharedState::instance().saveSettings(next, &w);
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
