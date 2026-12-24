#include "sheet.hpp"

#include "inks.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/SkinTraits.hpp"
#include "../skin/skinSheet.hpp"

#include <QHash>

#include <cstring>

namespace stencil::support {

  using stencil::gui::Palette;

  namespace {
    QString across(std::initializer_list<std::pair<double, QColor>> stops, bool vertical = false) {
      QString out = vertical ? QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1") : QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:0");
      for (const auto& [at, c] : stops) out += QStringLiteral(", stop:%1 %2").arg(at).arg(skinRgba(c));
      return out + QLatin1Char(')');
    }
    // tokens.css --cr-bar: dark under its words, ripening to gold at its far end, a white-gold flare on its head's edge.
    QString bar(const CreedTokens& t) {
      return across({{0, QColor(255, 246, 206, 200)}, {0.035, QColor(242, 222, 140, 80)}, {0.06, QColor(8, 22, 24, 230)},
                     {0.45, QColor(40, 44, 26, 230)}, {0.75, rwAlpha(t.goldDeep, 0.92)}, {1, QColor("#a8994a")}});
    }
    // tokens.css --cr-row-hot: a menu's hovered row, dark under its words, gold towards a white-gold flare at its far end.
    QString rowHot(const CreedTokens& t) {
      return across({{0, QColor(8, 22, 24, 230)}, {0.45, QColor(40, 44, 26, 230)}, {0.78, rwAlpha(t.goldDeep, 0.92)},
                     {0.9, QColor("#c9b75c")}, {0.98, QColor(255, 246, 206, 230)}, {1, QColor(255, 246, 206, 153)}});
    }
    // tokens.css --cr-cap (--cr-cap-hot under the pointer): the keycap's dark fill, top to foot.
    QString cap(bool hot) {
      return hot ? across({{0, QColor(40, 52, 46, 242)}, {1, QColor(10, 16, 14, 242)}}, true)
                 : across({{0, QColor(22, 34, 34, 235)}, {1, QColor(4, 10, 11, 235)}}, true);
    }
    // css grayscale(1): a dead control is grey throughout.
    QColor greyOf(const QColor& c) {
      const int v = qRound(0.2126 * c.red() + 0.7152 * c.green() + 0.0722 * c.blue());
      return QColor(v, v, v, c.alpha());
    }
    // tiles.css's dead rim, rgba(204, 218, 216, 0.24), flattened over the dead cap on the window sheet: Qt paints a
    // QSS border's sides and rounded corners apart, so a translucent one shows bright corners and broken sides (user report).
    QColor deadEdge(const CreedTokens& t) {
      return rwOver(QColor(204, 218, 216, 61), rwOver(t.disabledBg, rwOver(t.sheet, t.deep)));
    }
    QString face() { return QStringLiteral(R"("Myriad Pro", "Segoe UI", "Gill Sans", "Helvetica Neue", sans-serif)"); }   // tokens.css --cr-face
  }  // namespace

  QString creedOverlay(bool dark, const QString& accentKey) {
    const QColor accent = skinAccentOr(accentKey);
    const CreedTokens t = creedTokens(accent, dark, isCreedTurned(accent));
    const QHash<QString, QString> values{
        {"%CR_SEA%", t.sea.name()}, {"%CR_DEEP%", t.deep.name()}, {"%CR_GLASS%", skinRgba(t.glass)}, {"%CR_GLASS_HI%", skinRgba(t.glassHi)},
        {"%CR_SHEET%", rwOver(t.sheet, t.deep).name()}, {"%CR_MENU%", skinRgba(t.menu)}, {"%CR_SCRIM%", skinRgba(t.scrim)},
        {"%CR_WELL%", skinRgba(t.well)}, {"%CR_RULE%", skinRgba(t.rule)}, {"%CR_RULE_HI%", skinRgba(t.ruleHi)},
        {"%CR_FRAME%", skinRgba(t.frame)}, {"%CR_MUTED%", skinRgba(t.muted)}, {"%CR_DIM%", skinRgba(t.dim)},
        {"%CR_DEAD_BG%", skinRgba(t.disabledBg)}, {"%CR_DEAD_EDGE%", deadEdge(t).name()}, {"%CR_GOLD%", t.gold.name()}, {"%CR_GOLD_HI%", t.goldHi.name()}, {"%CR_GOLD_DEAD%", greyOf(t.gold).name()},
        {"%CR_GOLD_DEEP%", t.goldDeep.name()}, {"%CR_GOLD_INK%", t.goldInk.name()}, {"%CR_RIM%", t.rim.name()},
        {"%CR_RIM_HOT%", t.rimHot.name()}, {"%CR_INK%", t.ink.name()}, {"%CR_DANGER%", t.danger.name()},
        {"%CR_CAP%", cap(false)}, {"%CR_CAP_HOT%", cap(true)},
        {"%CR_BAR%", bar(t)}, {"%CR_ROW_HOT%", rowHot(t)},
        {"%CR_HAZE%", across({{0, QColor(255, 255, 255, 41)}, {0.65, QColor(255, 255, 255, 13)}, {1, QColor(255, 255, 255, 0)}})},
        {"%CR_RED%", across({{0, QColor(40, 12, 10, 204)}, {0.85, QColor("#a5392c")}, {1, QColor("#d0574c")}})},
        {"%CR_SUB_ARROW%", subMenuArrowPath(t.ink)}, {"%CR_TICK%", checkTickPath(QColor("#f6eebd"))}, {"%MENU_PAD_R%", QString::number(CTX_ROW_RIGHT_PAD_PX)},
        {"%CR_FACE%", face()}};
    return skinOverlay("creed", values);
  }

  QString buildCreedStylesheet(bool dark, const QString& accentKey) {
    return hoverlessSkinStylesheet(dark, accentKey, &creedOverlay);
  }

  QColor creedToken(const char* css, bool dark) {
    static const std::pair<const char*, QColor CreedTokens::*> ALIASES[] = {
        {"--accent-2", &CreedTokens::seaHi}, {"--on-accent", &CreedTokens::ink}, {"--dust-ink", &CreedTokens::ink},
        {"--dust-accent", &CreedTokens::mote}, {"--dust-accent-alt", &CreedTokens::gold}, {"--bg-page", &CreedTokens::sea},
        {"--bg-controls", &CreedTokens::glass}, {"--bg-coord-panel", &CreedTokens::glass}, {"--bg-coord-th", &CreedTokens::sheet},
        {"--bg-tooltip", &CreedTokens::menu}, {"--bg-tt-th", &CreedTokens::deep}, {"--bg-tt-td", &CreedTokens::menu},
        {"--bg-sel-panel", &CreedTokens::glass}, {"--bg-drop-hint", &CreedTokens::glass}, {"--bg-keywords", &CreedTokens::well},
        {"--border-main", &CreedTokens::rule}, {"--border-canvas", &CreedTokens::rule}, {"--border-coord", &CreedTokens::rule},
        {"--border-tooltip", &CreedTokens::frame}, {"--border-sel", &CreedTokens::rule}, {"--bg-sel-btn", &CreedTokens::glassHi},
        {"--bg-sel-btn-hov", &CreedTokens::seaHi}, {"--text-sel-btn", &CreedTokens::ink}, {"--border-hint", &CreedTokens::rule},
        {"--text-main", &CreedTokens::ink}, {"--text-label", &CreedTokens::ink}, {"--text-muted", &CreedTokens::muted},
        {"--section-title", &CreedTokens::ink}, {"--settings-title", &CreedTokens::ink}, {"--settings-label", &CreedTokens::muted},
        {"--text-info", &CreedTokens::muted}, {"--text-coord-h3", &CreedTokens::ink}, {"--text-sel-label", &CreedTokens::muted},
        {"--text-shortcut", &CreedTokens::muted}, {"--text-key", &CreedTokens::gold}, {"--text-empty", &CreedTokens::muted},
        {"--project-name-fg", &CreedTokens::ink}, {"--text-tooltip", &CreedTokens::ink}, {"--text-tt-header", &CreedTokens::gold},
        {"--input-bg", &CreedTokens::well}, {"--input-text", &CreedTokens::ink}, {"--danger", &CreedTokens::danger},
        {"--success", &CreedTokens::mote}, {"--warning", &CreedTokens::gold}, {"--disabled-bg", &CreedTokens::disabledBg},
        {"--disabled-text", &CreedTokens::dim}, {"--sb-thumb", &CreedTokens::ruleHi}, {"--sb-thumb-hover", &CreedTokens::ink},
        {"--sb-thumb-active", &CreedTokens::gold}, {"--resizer-grip", &CreedTokens::ruleHi},
        {"--drag-accent", &CreedTokens::gold}, {"--drag-shard", &CreedTokens::goldHi}};
    if (!std::strcmp(css, "--bg-coord-even")) return QColor(255, 255, 255, 10);
    if (!std::strcmp(css, "--bg-coord-hover")) return QColor(255, 255, 255, 26);
    return skinAlias(ALIASES, creedTokensNow(dark), css);
  }

  bool creedBubbleColors(const QString& objectName, QColor& fill, QColor& border) {
    const CreedTokens& t = creedTokensNow();
    border = t.rule;
    if (objectName == QLatin1String("chatCardUser")) fill = t.glassHi;
    else if (objectName == QLatin1String("chatCardAssistant")) fill = t.glass;
    else if (objectName == QLatin1String("chatCardError")) { fill = QColor(48, 14, 12, 204); border = t.danger; }
    else return false;
    return true;
  }

  // windows.css .chat-msg-assistant: its pale bar on its outer side, swapped with the sides.
  QString creedChatCardSheet(bool swapped) {
    const CreedTokens& t = creedTokensNow();
    return QStringLiteral(
               "#chatCardUser{background:%1;border:1px solid %3;border-radius:2px;}"
               "#chatCardAssistant, #chatResult, #chatCardMuted{background:%2;border:1px solid %3;border-%8:2px solid %4;border-radius:2px;}"
               "#chatCardError{background:rgba(48,14,12,0.8);border:1px solid %5;border-%8:2px solid %5;border-radius:2px;}"
               "#chatCardUser QLabel, #chatCardAssistant QLabel, #chatResult QLabel, #chatCardError QLabel{color:%6;background:transparent;}"
               "#chatCardMuted QLabel{color:%7;background:transparent;}")
        .arg(skinRgba(t.glassHi), skinRgba(t.glass), skinRgba(t.rule), skinRgba(t.ruleHi), t.danger.name(), t.ink.name(), skinRgba(t.muted))
        .arg(swapped ? "right" : "left");
  }

  QString creedChatDockSheet() {
    const CreedTokens& t = creedTokensNow();
    return QStringLiteral(
               "#chatTitleBar{background:%7;border:1px solid %1;border-bottom:1px solid qlineargradient(x1:0,y1:0,x2:1,y2:0,"
               "stop:0 %2,stop:0.8 rgba(0,0,0,0),stop:1 rgba(0,0,0,0));}"
               "#chatTitleBar QToolButton{min-width:21px;max-width:21px;min-height:21px;max-height:21px;padding:0;"
               "border:1px solid %3;border-radius:11px;background:%4;}"
               "#chatTitleBar QToolButton:hover{border-color:%5;background:%6;}"
               "#chatBody{background:%7;border:1px solid %1;border-top:none;}"
               "#chatBody QScrollArea, #chatBody QScrollArea > QWidget > QWidget{background:transparent;border:none;}"
               "#chatInputArea{background:%7;border-top:1px solid %8;}"
               "#chatInput{background:%9;color:%10;border:1px solid %8;border-radius:8px;padding:6px 8px;font-size:14px;font-family:%11;}"
               "#chatInput:focus{border:1px solid %1;}"
               "QLabel#chatNoteLabel{color:%12;background:transparent;}"
               "QLabel#chatMsgBy{color:%12;font-size:11px;font-weight:600;background:transparent;}")
        .arg(skinRgba(t.frame), skinRgba(t.ruleHi), t.rim.name(), cap(false), t.rimHot.name(), cap(true), rwOver(t.sheet, t.deep).name(), skinRgba(t.rule),
             skinRgba(t.well))
        .arg(t.ink.name(), face(), skinRgba(t.muted));
  }

  QString creedPlacementActiveSheet() {
    const CreedTokens& t = creedTokensNow();
    return QStringLiteral("background:%1;border:1px solid %2;border-radius:11px;").arg(bar(t), t.rimHot.name());   // round, as the header's keys
  }

  Palette creedPalette(bool dark) {
    static FacePalettes kept;
    const QColor accent = skinAccentOr(QString());
    return kept.of(dark, accent.rgb(), [&accent, dark] {
      const CreedTokens t = creedTokens(accent, dark, isCreedTurned(accent));
      Palette p = stencil::gui::unskinnedPalette(dark, accent.name());
      p.bgPage = p.bgContainer = p.bgCanvas = t.sea;
      p.bgControls = p.bgSelPanel = rwOver(t.glass, t.sea);
      p.borderMain = p.borderCanvas = p.borderSel = rwOver(t.rule, t.sea);
      p.textMain = p.textSelBtn = p.inputText = t.ink;
      p.textSelLabel = p.textMuted = rwOver(t.muted, t.deep);
      p.textKey = t.gold;
      p.bgSelBtn = rwOver(t.glassHi, t.sea);
      p.bgSelBtnHov = t.seaHi;
      p.inputBg = rwOver(t.well, t.sea);
      p.danger = t.danger;
      p.warning = t.gold;
      p.disabledText = rwOver(t.dim, t.deep);
      p.onAccent = t.ink;
      return p;
    });
  }

}  // namespace stencil::support
