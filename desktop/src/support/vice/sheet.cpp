#include "sheet.hpp"

#include "paint.hpp"
#include "inks.hpp"
#include "../aqua/still.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/SkinTraits.hpp"
#include "../skin/skinSheet.hpp"

#include <QHash>

namespace stencil::support {

  using stencil::gui::Palette;

  namespace {
    const QString& overlayTemplate() {
      static const QString tpl = stencil::gui::readStylesheet(QStringLiteral("vice"));
      return tpl;
    }
  }  // namespace

  QString viceOverlay(bool dark, const QString& accentKey) {
    const ViceTokens t = viceTokens(skinAccentOr(accentKey), dark);
    const QHash<QString, QString> values{
        {"%VC_PINK%", t.pink.name()}, {"%VC_PINK_RING%", QStringLiteral("rgba(%1, %2, %3, 140)").arg(t.pink.red()).arg(t.pink.green()).arg(t.pink.blue())},
        {"%VC_DEEP%", t.deep.name()}, {"%VC_BLACK%", t.black.name()},
        {"%VC_GROUND%", t.ground.name()}, {"%VC_NIGHT%", t.night.name()}, {"%VC_CARD%", t.card.name()},
        {"%VC_BLUE%", t.blue.name()}, {"%VC_SKY%", t.sky.name()}, {"%VC_GREEN%", t.green.name()},
        {"%VC_DEAD%", t.dead.name()}, {"%VC_DEAD_INK%", t.deadInk.name()}, {"%VC_MONEY%", t.money.name()},
        {"%VC_INK%", t.ink.name()}, {"%VC_HINT_INK%", (dark ? t.ink : t.night).name()}, {"%VC_MUTED%", t.muted.name()}, {"%VC_DANGER%", t.danger.name()},
        {"%VC_DISABLED%", t.disabledText.name()}, {"%VC_FIELD_EDGE%", t.fieldEdge.name()}, {"%VC_MENU_HEAD%", t.menuHead.name()},
        // A menu's slate is --vc-legend at 97%: its popup window is made sheer (vice/frames.cpp) so the 3% shows through.
        {"%VC_LEGEND%", skinRgba(t.legend)},
        {"%VC_VEIL_DEEP%", skinRgba(t.veilDeep)},
        // windows.css: the help box a sheer black band (rgba 8 8 10 / .88), the overlay's veil black at 70%.
        {"%VC_TIP%", skinRgba(VC_TIP_BAND)}, {"%VC_BACKDROP%", skinRgba(rwAlpha(t.black, 0.7))},
        {"%VC_COORD_TABLE%", t.coordTable.name()}, {"%VC_COORD_EVEN%", t.coordEven.name()},
        {"%VC_C64_SCREEN%", QString::fromLatin1(VC_C64_SCREEN)}, {"%VC_C64_INK%", QString::fromLatin1(VC_C64_INK)},
        {"%VC_USER_MSG%", rwMix(t.sea, 0.7, t.blue).name()},
        {"%VC_CARD_IMG%", viceCardImagePath(false)}, {"%VC_WINDOW_IMG%", viceCardImagePath(true)},
        {"%VC_ROW_BAR%", viceBarImagePath(t.green)}, {"%VC_ROW_DANGER%", viceBarImagePath(t.danger)},
        {"%VC_ROW_CHOSEN%", viceBarImagePath(t.green, t.pink)},
        {"%MENU_PAD_R%", QString::number(VICE_TRAITS.menuRightPadPx)}};
    return stencil::gui::fillStylesheetTokens(overlayTemplate(), values);
  }

  QString buildViceStylesheet(bool dark, const QString& accentKey) {
    setSkinAccent(stencil::gui::accentPrimary(accentKey));
    // The app sheet's hover fills would cover the painted tiles: the overlay states each hover itself.
    return withoutHover(stencil::gui::buildStylesheet(dark, accentKey)) + viceOverlay(dark, accentKey);
  }

  QColor viceToken(const char* css, bool) {
    // Every base token tokens.css re-points at one of the skin's own.
    static const std::pair<const char*, QColor ViceTokens::*> ALIASES[] = {
        {"--bg-coord-table", &ViceTokens::coordTable}, {"--bg-coord-even", &ViceTokens::coordEven},
        {"--accent-2", &ViceTokens::deep}, {"--dust-ink", &ViceTokens::ink}, {"--dust-accent", &ViceTokens::pink},
        {"--dust-accent-alt", &ViceTokens::sky}, {"--bg-page", &ViceTokens::black}, {"--bg-container", &ViceTokens::black},
        {"--bg-controls", &ViceTokens::night}, {"--bg-coord-hover", &ViceTokens::green}, {"--bg-coord-th", &ViceTokens::black},
        {"--bg-tooltip", &ViceTokens::night}, {"--bg-tt-th", &ViceTokens::black}, {"--bg-tt-td", &ViceTokens::night},
        {"--bg-sel-panel", &ViceTokens::night}, {"--bg-drop-hint", &ViceTokens::night}, {"--bg-keywords", &ViceTokens::night},
        {"--border-canvas", &ViceTokens::black}, {"--border-coord", &ViceTokens::black}, {"--border-tooltip", &ViceTokens::pink},
        {"--border-sel", &ViceTokens::black}, {"--bg-sel-btn", &ViceTokens::blue}, {"--bg-sel-btn-hov", &ViceTokens::green},
        {"--text-sel-btn", &ViceTokens::ink}, {"--border-hint", &ViceTokens::card}, {"--text-main", &ViceTokens::ink},
        {"--text-label", &ViceTokens::ink}, {"--text-muted", &ViceTokens::muted}, {"--section-title", &ViceTokens::pink},
        {"--settings-title", &ViceTokens::pink}, {"--settings-label", &ViceTokens::pink}, {"--text-info", &ViceTokens::ink},
        {"--text-coord-h3", &ViceTokens::pink}, {"--text-sel-label", &ViceTokens::pink}, {"--text-shortcut", &ViceTokens::muted},
        {"--text-key", &ViceTokens::pink}, {"--text-empty", &ViceTokens::muted}, {"--project-name-fg", &ViceTokens::pink},
        {"--text-tooltip", &ViceTokens::ink}, {"--text-tt-header", &ViceTokens::pink}, {"--input-text", &ViceTokens::ink},
        {"--danger", &ViceTokens::danger}, {"--success", &ViceTokens::success}, {"--warning", &ViceTokens::warning},
        {"--disabled-bg", &ViceTokens::night}, {"--sb-track", &ViceTokens::black}, {"--sb-thumb", &ViceTokens::pink},
        {"--sb-thumb-hover", &ViceTokens::pink}, {"--sb-thumb-active", &ViceTokens::deep}, {"--resizer-grip", &ViceTokens::card}};
    return skinAlias(ALIASES, viceTokensNow(), css);
  }

  bool viceBubbleColors(const QString& objectName, QColor& fill, QColor& border) {
    const ViceTokens& t = viceTokensNow();
    border = t.black;
    if (objectName == QLatin1String("chatCardUser")) fill = t.blue;   // chat.css .chat-msg-user: --vc-blue
    else if (objectName == QLatin1String("chatCardAssistant")) fill = t.slate;
    else if (objectName == QLatin1String("chatCardError")) { fill = rwMix(t.black, 0.84, t.pink); border = t.pink; }
    else return false;
    return true;
  }

  QString viceChatCardSheet(bool swapped) {
    const ViceTokens& t = viceTokensNow();
    QColor user, assistant, error, rim, errorRim;
    viceBubbleColors(QStringLiteral("chatCardUser"), user, rim);
    viceBubbleColors(QStringLiteral("chatCardAssistant"), assistant, rim);
    viceBubbleColors(QStringLiteral("chatCardError"), error, errorRim);
    const QString right = QStringLiteral("border-radius:9px;border-bottom-right-radius:0;");
    const QString left = QStringLiteral("border-radius:9px;border-bottom-left-radius:0;");
    return QStringLiteral(
               "#chatCardUser{background:%1;border:2px solid %4;%6}#chatCardUser QLabel{color:%8;background:transparent;}"
               "#chatCardAssistant, #chatResult{background:%2;border:2px solid %4;%7}"
               "#chatCardAssistant QLabel, #chatResult QLabel{color:%8;background:transparent;}"
               "#chatCardMuted{background:%2;border:2px solid %4;border-radius:9px;}#chatCardMuted QLabel{color:%9;background:transparent;}"
               "#chatCardError{background:%3;border:2px solid %5;padding:4px 5px;%7}#chatCardError QLabel{color:%5;font-weight:bold;background:transparent;}")
        .arg(user.name(), assistant.name(), error.name(), t.black.name(), t.pink.name(),
             swapped ? left : right, swapped ? right : left, t.ink.name(), t.muted.name());
  }

  QString viceChatDockSheet() {
    return QStringLiteral(
        "#chatTitleBar{background:transparent;border:0;border-bottom:2px solid %1;}"
        "#chatTitleBar QToolButton{min-width:34px;max-width:34px;min-height:23px;max-height:23px;padding:0;border:0;background:transparent;}"
        "#chatBody, #chatInputArea, #chatBody QScrollArea, #chatBody QScrollArea > QWidget > QWidget{background:transparent;border:0;}"
        "QLabel#chatNoteLabel, QLabel#chatMsgBy{color:%2;background:transparent;}")
        .arg(viceTokensNow().black.name(), viceTokensNow().muted.name());
  }

  // tokens.css re-points the base tokens at the skin's own: a Palette per face and accent, built once.
  Palette vicePalette(bool dark) {
    static FacePalettes kept;
    const QColor accent = skinAccentOr(QString());
    return kept.of(dark, accent.rgb(), [&accent, dark] {
      const ViceTokens t = viceTokens(accent, dark);
      Palette p = stencil::gui::unskinnedPalette(dark, accent.name());
      p.bgPage = p.bgContainer = t.black;
      p.bgCanvas = t.card;
      p.bgControls = p.bgSelPanel = t.night;
      p.borderMain = p.borderCanvas = p.borderSel = t.black;
      p.textMain = p.textSelBtn = p.inputText = t.ink;
      p.textSelLabel = p.textKey = t.pink;
      p.textMuted = t.muted;
      p.bgSelBtn = t.blue;
      p.bgSelBtnHov = p.bgCoordHover = t.green;
      p.inputBg = t.slate;
      p.danger = t.danger;
      p.warning = t.warning;
      p.disabledText = t.disabledText;
      return p;
    });
  }

}  // namespace stencil::support
