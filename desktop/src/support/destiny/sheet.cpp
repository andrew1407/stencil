#include "sheet.hpp"

#include "inks.hpp"
#include "../aqua/still.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/SkinTraits.hpp"
#include "../skin/skinSheet.hpp"

#include <QHash>

#include <cstring>

namespace stencil::support {

  using stencil::gui::Palette;

  namespace {
    const QString& overlayTemplate() {
      static const QString tpl = stencil::gui::readStylesheet(QStringLiteral("destiny"));
      return tpl;
    }

    // tokens.css --ds-slot-fill / -hot / -burn: radial-gradient(circle at 50% 42%, …), its far corner at 0.77 of a side.
    QString slotGradient(const QColor& a, double at, const QColor& b, const QColor& c) {
      return QStringLiteral("qradialgradient(cx:0.5, cy:0.42, radius:0.77, fx:0.5, fy:0.42, stop:0 %1, stop:%2 %3, stop:1 %4)")
          .arg(skinRgba(a)).arg(at).arg(skinRgba(b), skinRgba(c));
    }
    // --ds-bar: the accent fading out to the right.
    QString barGradient(const DestinyTokens& t) {
      QColor clear = t.barMid;
      clear.setAlpha(0);
      return QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %1, stop:0.55 %2, stop:1 %3)")
          .arg(skinRgba(t.barHead), skinRgba(t.barMid), skinRgba(clear));
    }
    QString head() { return QStringLiteral(R"("Roboto Condensed", "Arial Narrow", "Helvetica Neue", sans-serif)"); }   // tokens.css --ds-head
  }  // namespace

  QString destinyOverlay(bool dark, const QString& accentKey) {
    const DestinyTokens t = destinyTokens(skinAccentOr(accentKey), dark);
    const QColor black(t.black);
    const QHash<QString, QString> values{
        {"%DS_GLOW%", t.glow.name()}, {"%DS_LIT%", t.lit.name()}, {"%DS_SLOT%", t.slot.name()}, {"%DS_BLACK%", black.name()},
        {"%DS_GROUND%", t.ground.name()}, {"%DS_PANEL%", skinRgba(t.panel)}, {"%DS_WELL%", t.well.name()},
        {"%DS_TILE%", t.tile.name()}, {"%DS_TILE2%", t.tile2.name()}, {"%DS_RULE%", t.rule.name()}, {"%DS_RULE_HI%", t.ruleHi.name()},
        {"%DS_FRAME%", t.frame.name()}, {"%DS_INK%", t.ink.name()}, {"%DS_MUTED%", t.muted.name()}, {"%DS_LABEL%", t.label.name()}, {"%DS_DIM%", t.dim.name()},
        {"%DS_SLOT_INK%", t.slotInk.name()}, {"%DS_BAR_INK%", t.barInk.name()}, {"%DS_DANGER%", t.danger.name()},
        {"%DS_MENU%", skinRgba(t.menu)}, {"%DS_NOTE%", skinRgba(t.note)}, {"%DS_SHEET%", rwOver(t.sheet, t.ground).name()},
        {"%DS_STRIP%", skinRgba(t.strip)}, {"%DS_SCRIM%", skinRgba(t.scrim)}, {"%DS_TRACK_RULE%", t.trackRule.name()},
        {"%DS_SLOT_EDGE%", oklchMix(t.litLch, 0.7, toOklch(black)).name()},
        {"%DS_DEAD_EDGE%", oklchMix(t.ruleLch, 0.45, toOklch(black)).name()},
        {"%DS_FILL%", slotGradient(t.lit, 0.58, t.slot, t.deep)},
        {"%DS_HOT%", slotGradient(oklchMix(t.flareLch, 0.55, t.litLch), 0.5, t.lit, t.slot)},
        {"%DS_BURN%", slotGradient(t.flare, 0.45, t.lit, t.slot)},
        {"%DS_RED%", slotGradient(QColor("#c23a30"), 0.58, QColor("#8f2420"), QColor("#4a100e"))},
        {"%DS_BAR%", barGradient(t)}, {"%DS_SELECTION%", t.slot.name()},
        {"%DS_SUB_ARROW%", subMenuArrowPath(t.ink)}, {"%MENU_PAD_R%", QString::number(CTX_ROW_RIGHT_PAD_PX)},
        {"%DS_HEAD%", head()}};
    return stencil::gui::fillStylesheetTokens(overlayTemplate(), values);
  }

  QString buildDestinyStylesheet(bool dark, const QString& accentKey) {
    setSkinAccent(stencil::gui::accentPrimary(accentKey));
    return withoutHover(stencil::gui::buildStylesheet(dark, accentKey)) + destinyOverlay(dark, accentKey);
  }

  QColor destinyToken(const char* css, bool dark) {
    static const std::pair<const char*, QColor DestinyTokens::*> ALIASES[] = {
        {"--accent-2", &DestinyTokens::lit}, {"--on-accent", &DestinyTokens::slotInk}, {"--dust-ink", &DestinyTokens::ink},
        {"--dust-accent", &DestinyTokens::glow}, {"--dust-accent-alt", &DestinyTokens::lit}, {"--bg-page", &DestinyTokens::ground},
        {"--bg-controls", &DestinyTokens::panel}, {"--bg-coord-panel", &DestinyTokens::panel}, {"--bg-coord-table", &DestinyTokens::tile2},
        {"--bg-coord-even", &DestinyTokens::tile}, {"--bg-coord-hover", &DestinyTokens::slot}, {"--bg-tooltip", &DestinyTokens::tile2},
        {"--bg-tt-td", &DestinyTokens::tile2}, {"--bg-sel-panel", &DestinyTokens::panel}, {"--bg-drop-hint", &DestinyTokens::panel},
        {"--bg-keywords", &DestinyTokens::well}, {"--border-main", &DestinyTokens::rule}, {"--border-canvas", &DestinyTokens::rule},
        {"--border-coord", &DestinyTokens::rule}, {"--border-tooltip", &DestinyTokens::ruleHi}, {"--border-sel", &DestinyTokens::rule},
        {"--bg-sel-btn", &DestinyTokens::slot}, {"--bg-sel-btn-hov", &DestinyTokens::lit}, {"--text-sel-btn", &DestinyTokens::ink},
        {"--border-hint", &DestinyTokens::rule}, {"--text-main", &DestinyTokens::ink}, {"--text-label", &DestinyTokens::ink},
        {"--text-muted", &DestinyTokens::muted}, {"--section-title", &DestinyTokens::label}, {"--settings-title", &DestinyTokens::label},
        {"--settings-label", &DestinyTokens::muted}, {"--text-info", &DestinyTokens::muted}, {"--text-coord-h3", &DestinyTokens::label},
        {"--text-sel-label", &DestinyTokens::muted}, {"--text-shortcut", &DestinyTokens::muted}, {"--text-key", &DestinyTokens::glow},
        {"--text-empty", &DestinyTokens::muted}, {"--project-name-fg", &DestinyTokens::ink}, {"--text-tooltip", &DestinyTokens::ink},
        {"--text-tt-header", &DestinyTokens::label}, {"--input-bg", &DestinyTokens::well}, {"--input-text", &DestinyTokens::ink},
        {"--danger", &DestinyTokens::danger}, {"--success", &DestinyTokens::glow}, {"--warning", &DestinyTokens::warning},
        {"--disabled-bg", &DestinyTokens::tile2}, {"--disabled-text", &DestinyTokens::dim}, {"--sb-thumb", &DestinyTokens::lit},
        {"--sb-thumb-hover", &DestinyTokens::glow}, {"--sb-thumb-active", &DestinyTokens::frame}, {"--resizer-grip", &DestinyTokens::lit}};
    const DestinyTokens& t = destinyTokensNow(dark);
    // The coordinate and tip heads: black by night, the tile by day.
    if (!std::strcmp(css, "--bg-coord-th") || !std::strcmp(css, "--bg-tt-th")) return dark ? t.black : t.tile;
    return skinAlias(ALIASES, t, css);
  }

  bool destinyBubbleColors(const QString& objectName, QColor& fill, QColor& border) {
    const DestinyTokens& t = destinyTokensNow();
    border = t.rule;
    if (objectName == QLatin1String("chatCardUser")) fill = t.tile;
    else if (objectName == QLatin1String("chatCardAssistant")) fill = rwOver(t.strip, t.ground);
    else if (objectName == QLatin1String("chatCardError")) { fill = QColor(40, 10, 9); border = t.danger; }
    else return false;
    return true;
  }

  // windows.css .chat-msg: every bubble's lit bar on its outer side (the user's right, the assistant's left), swapped with the sides.
  QString destinyChatCardSheet(bool swapped) {
    const DestinyTokens& t = destinyTokensNow();
    QColor user, assistant, error, rim, errorRim;
    destinyBubbleColors(QStringLiteral("chatCardUser"), user, rim);
    destinyBubbleColors(QStringLiteral("chatCardAssistant"), assistant, rim);
    destinyBubbleColors(QStringLiteral("chatCardError"), error, errorRim);
    return QStringLiteral(
               "#chatCardUser{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 %1,stop:1 %2);border:1px solid %3;border-%10:2px solid %5;border-radius:0;}"
               "#chatCardAssistant, #chatResult, #chatCardMuted{background:%4;border:1px solid %3;border-%11:2px solid %5;border-radius:0;}"
               "#chatCardError{background:%6;border:1px solid %7;border-%11:2px solid %7;border-radius:0;}"   // windows.css: its outer rule the danger
               "#chatCardUser QLabel, #chatCardAssistant QLabel, #chatResult QLabel, #chatCardError QLabel{color:%8;background:transparent;}"
               "#chatCardMuted QLabel{color:%9;background:transparent;}")
        .arg(user.name(), t.tile2.name(), rim.name(), assistant.name(), t.lit.name(), error.name(), errorRim.name(), t.ink.name(),
             t.muted.name())
        .arg(swapped ? "left" : "right", swapped ? "right" : "left");
  }

  QString destinyChatDockSheet() {
    const DestinyTokens& t = destinyTokensNow();
    const QColor sheet = rwOver(t.sheet, t.ground), clear(0, 0, 0, 0);
    const QString edge = oklchMix(t.litLch, 0.7, toOklch(t.black)).name();
    return QStringLiteral(
               "#chatTitleBar{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %1,stop:0.55 %2,stop:0.85 %3,stop:1 %3);"
               "border:1px solid %4;border-bottom:1px solid qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %5,stop:0.6 %6,stop:1 %3);}"
               "#chatTitleBar QToolButton{min-width:21px;max-width:21px;min-height:21px;max-height:21px;padding:0;"
               "border:1px solid %7;border-radius:1px;background:%8;}"
               "#chatTitleBar QToolButton:hover{border-color:%9;background:%10;}"
               "#chatBody{background:%11;border:1px solid %4;border-top:none;}"
               "#chatBody QScrollArea, #chatBody QScrollArea > QWidget > QWidget{background:transparent;border:none;}"
               "#chatInputArea{background:%11;border-top:1px solid %12;}"
               "#chatInput{background:%13;color:%14;border:1px solid %12;border-radius:8px;padding:6px 8px;font-size:14px;font-family:%15;}"
               "#chatInput:focus{border:1px solid %5;}"
               "QLabel#chatNoteLabel{color:%16;background:transparent;}"
               "QLabel#chatMsgBy{color:%16;font-size:11px;font-weight:600;background:transparent;}"
               "#chatAttachChip{background:%13;border:1px solid %12;border-radius:0;}"
               "#chatAttachChip QLabel{color:%14;font-size:11px;background:transparent;}"
               "#chatAttachRemove{border:none;background:transparent;color:%14;font-size:13px;padding:0 2px;}"
               "#chatAttachRemove:hover{color:%17;}")
        .arg(skinRgba(rwAlpha(t.lit, 0.75)), skinRgba(rwAlpha(t.slot, 0.4)), skinRgba(clear), t.ruleHi.name(), t.lit.name(),
             skinRgba(rwAlpha(t.lit, 0.3)), edge, slotGradient(t.lit, 0.58, t.slot, t.deep), t.ruleHi.name())
        .arg(slotGradient(oklchMix(t.flareLch, 0.55, t.litLch), 0.5, t.lit, t.slot), sheet.name(), t.rule.name(), t.well.name(),
             t.ink.name(), head(), t.muted.name(),
             t.glow.name());
  }

  QString destinyPlacementActiveSheet() {
    const DestinyTokens& t = destinyTokensNow();
    return QStringLiteral("background:%1;border:1px solid %2;border-radius:1px;").arg(slotGradient(t.flare, 0.45, t.lit, t.slot), t.frame.name());
  }

  Palette destinyPalette(bool dark) {
    static FacePalettes kept;
    const QColor accent = skinAccentOr(QString());
    return kept.of(dark, accent.rgb(), [&accent, dark] {
      const DestinyTokens t = destinyTokens(accent, dark);
      Palette p = stencil::gui::unskinnedPalette(dark, accent.name());
      p.bgPage = p.bgContainer = p.bgCanvas = t.ground;
      p.bgControls = p.bgSelPanel = rwOver(t.panel, t.ground);
      p.borderMain = p.borderCanvas = p.borderSel = t.rule;
      p.textMain = p.textSelBtn = p.inputText = t.ink;
      p.textSelLabel = p.textMuted = t.muted;
      p.textKey = t.glow;
      p.bgSelBtn = t.slot;
      p.bgSelBtnHov = t.lit;
      p.bgCoordHover = t.slot;
      p.inputBg = t.well;
      p.danger = t.danger;
      p.warning = t.warning;
      p.disabledText = t.dim;
      p.onAccent = t.slotInk;
      return p;
    });
  }

}  // namespace stencil::support
