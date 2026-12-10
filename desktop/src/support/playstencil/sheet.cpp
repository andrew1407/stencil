#include "sheet.hpp"

#include "config.hpp"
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
      static const QString tpl = stencil::gui::readStylesheet(QStringLiteral("playstencil"));
      return tpl;
    }
    QString face() { return QStringLiteral(R"("Helvetica Neue", "Segoe UI", Arial, sans-serif)"); }   // tokens.css --ps-face
    QColor pane(const PsTokens& t) { return rwOver(t.sheet, t.deep); }
    QString paneOf(const PsTokens& t) { return psDown(rwOver(t.sheetHi, t.deep), pane(t), 0.4); }
    // tokens.css --ps-row-hot: the focus wash at its head, fading right, gone by its end.
    QString rowHot(const PsTokens& t) {
      return QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %1, stop:0.7 %2, stop:1 transparent)").arg(skinRgba(t.rowHot), skinRgba(t.rowHotMid));
    }
    QColor withAlpha(QColor c, double k) {
      c.setAlphaF(c.alphaF() * k);
      return c;
    }
  }  // namespace

  QString psDown(const QColor& top, const QColor& foot, double footAt) {
    return QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:%3 %2)").arg(skinRgba(top), skinRgba(foot)).arg(footAt);
  }

  PsTokens playStencilTokensFor(bool dark, const QString& accentKey) {
    const QColor accent = skinAccentOr(accentKey);
    return playStencilTokens(accent, psIsPale(accent.name()), dark);
  }

  QString playStencilOverlay(bool dark, const QString& accentKey) {
    const PsTokens t = playStencilTokensFor(dark, accentKey);
    const QHash<QString, QString> values{
        {"%PS_MID%", t.mid.name()}, {"%PS_DEEP%", t.deep.name()}, {"%PS_SHEET%", pane(t).name()}, {"%PS_PANE%", paneOf(t)},
        {"%PS_MENU%", skinRgba(t.menu)}, {"%PS_SCRIM%", skinRgba(t.scrim)}, {"%PS_INK%", t.ink.name()}, {"%PS_MUTED%", skinRgba(t.muted)},
        {"%PS_DIM%", skinRgba(t.dim)}, {"%PS_RULE%", skinRgba(t.rule)}, {"%PS_RULE_HI%", skinRgba(t.ruleHi)}, {"%PS_WELL%", skinRgba(t.well)},
        {"%PS_FAINT%", skinRgba(t.faint)}, {"%PS_GLASS%", psDown(t.glassTop, t.glassFoot)}, {"%PS_KEY%", psDown(t.keyTop, t.keyFoot)},
        {"%PS_KEY_HOT%", psDown(t.keyHotTop, t.keyHotFoot)}, {"%PS_LIT%", psDown(t.litTop, t.litFoot)},
        {"%PS_LIT_FLAT%", skinRgba(rwOver(t.litFoot, t.deep))}, {"%PS_ROW_HOT%", rowHot(t)}, {"%PS_DANGER%", t.danger.name()},
        {"%PS_DEAD_BG%", skinRgba(t.disabledBg)}, {"%PS_HALO_SOFT%", skinRgba(withAlpha(t.halo, 0.35))},
        {"%PS_HALO_HALF%", skinRgba(withAlpha(t.halo, 0.5))}, {"%PS_HALO_TENTH%", skinRgba(withAlpha(t.halo, 0.1))},
        {"%PS_SUB_ARROW%", subMenuArrowPath(t.ink)}, {"%PS_TICK%", checkTickPath(t.ink)}, {"%MENU_PAD_R%", QString::number(CTX_ROW_RIGHT_PAD_PX)},
        {"%PS_FACE%", face()}};
    return stencil::gui::fillStylesheetTokens(overlayTemplate(), values);
  }

  QString buildPlayStencilStylesheet(bool dark, const QString& accentKey) {
    setSkinAccent(stencil::gui::accentPrimary(accentKey));
    return withoutHover(stencil::gui::buildStylesheet(dark, accentKey)) + playStencilOverlay(dark, accentKey);
  }

  QColor playStencilToken(const char* css, bool dark) {
    static const std::pair<const char*, QColor PsTokens::*> ALIASES[] = {
        {"--accent-2", &PsTokens::hi}, {"--on-accent", &PsTokens::deep}, {"--dust-ink", &PsTokens::ink},
        {"--dust-accent", &PsTokens::ink}, {"--dust-accent-alt", &PsTokens::hi}, {"--bg-page", &PsTokens::mid},
        {"--bg-coord-th", &PsTokens::sheet}, {"--bg-tooltip", &PsTokens::menu}, {"--bg-tt-th", &PsTokens::deep}, {"--bg-tt-td", &PsTokens::menu},
        {"--bg-sel-panel", &PsTokens::sheet}, {"--bg-keywords", &PsTokens::well}, {"--border-main", &PsTokens::rule},
        {"--border-canvas", &PsTokens::rule}, {"--border-coord", &PsTokens::rule}, {"--border-tooltip", &PsTokens::ruleHi},
        {"--border-sel", &PsTokens::rule}, {"--text-sel-btn", &PsTokens::ink}, {"--border-hint", &PsTokens::rule},
        {"--text-main", &PsTokens::ink}, {"--text-label", &PsTokens::ink}, {"--text-muted", &PsTokens::muted},
        {"--section-title", &PsTokens::ink}, {"--settings-title", &PsTokens::ink}, {"--settings-label", &PsTokens::muted},
        {"--text-info", &PsTokens::muted}, {"--text-coord-h3", &PsTokens::ink}, {"--text-sel-label", &PsTokens::muted},
        {"--text-shortcut", &PsTokens::muted}, {"--text-key", &PsTokens::ink}, {"--text-empty", &PsTokens::muted},
        {"--project-name-fg", &PsTokens::ink}, {"--text-tooltip", &PsTokens::ink}, {"--text-tt-header", &PsTokens::ink},
        {"--input-bg", &PsTokens::well}, {"--input-text", &PsTokens::ink}, {"--danger", &PsTokens::danger},
        {"--success", &PsTokens::success}, {"--warning", &PsTokens::warning}, {"--disabled-bg", &PsTokens::disabledBg},
        {"--disabled-text", &PsTokens::dim}, {"--sb-thumb", &PsTokens::ruleHi}, {"--sb-thumb-hover", &PsTokens::ink},
        {"--sb-thumb-active", &PsTokens::ink}, {"--resizer-grip", &PsTokens::ruleHi}};
    const PsTokens& t = playStencilTokensNow(dark);
    if (!std::strcmp(css, "--on-accent") && t.pale && !dark) return t.ink;
    if (!std::strcmp(css, "--bg-coord-even")) return t.pale && !dark ? QColor(51, 55, 63, 13) : QColor(255, 255, 255, 13);
    if (!std::strcmp(css, "--bg-coord-hover")) return t.faint;
    if (!std::strcmp(css, "--bg-sel-btn")) return t.faint;
    if (!std::strcmp(css, "--bg-sel-btn-hov")) return t.rule;
    for (const char* clear : {"--bg-container", "--bg-controls", "--bg-info", "--bg-coord-panel", "--bg-coord-table", "--bg-drop-hint"})
      if (!std::strcmp(css, clear)) return QColor(0, 0, 0, 0);
    return skinAlias(ALIASES, t, css);
  }

  bool playStencilBubbleColors(const QString& objectName, QColor& fill, QColor& border) {
    const PsTokens& t = playStencilTokensNow();
    border = t.rule;
    if (objectName == QLatin1String("chatCardUser")) fill = rwOver(t.glassHiTop, t.mid);
    else if (objectName == QLatin1String("chatCardAssistant")) fill = rwOver(t.glassTop, t.mid);
    else if (objectName == QLatin1String("chatCardError")) { fill = QColor(120, 20, 20, 115); border = t.danger; }
    else return false;
    return true;
  }

  QString playStencilChatCardSheet(bool swapped) {
    const PsTokens& t = playStencilTokensNow();
    return QStringLiteral(
               "#chatCardUser{background:%1;border:1px solid %3;border-radius:10px;}"
               "#chatCardAssistant, #chatResult, #chatCardMuted{background:%2;border:1px solid %3;border-%8:2px solid %4;border-radius:10px;}"
               "#chatCardError{background:rgba(120,20,20,0.45);border:1px solid %5;border-%8:2px solid %5;border-radius:10px;}"
               "#chatCardUser QLabel, #chatCardAssistant QLabel, #chatResult QLabel, #chatCardError QLabel{color:%6;background:transparent;}"
               "#chatCardMuted QLabel{color:%7;background:transparent;}")
        .arg(psDown(t.glassHiTop, t.glassHiFoot), psDown(t.glassTop, t.glassFoot), skinRgba(t.rule), skinRgba(t.ruleHi), t.danger.name(),
             t.ink.name(), skinRgba(t.muted))
        .arg(swapped ? "right" : "left");
  }

  // windows.css #chat-panel: the window's pane (--ps-pane, .9 see-through) under a clear header in a fading white rule.
  QString playStencilChatDockSheet() {
    const PsTokens& t = playStencilTokensNow();
    return QStringLiteral(
               "#chatTitleBar{background:%1;border:1px solid %2;border-top-left-radius:14px;border-top-right-radius:14px;"
               "border-bottom:1px solid qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %2,stop:0.8 rgba(0,0,0,0),stop:1 rgba(0,0,0,0));}"
               "#chatTitleBar QToolButton{min-width:21px;max-width:21px;min-height:21px;max-height:21px;padding:0;"
               "border:1px solid %2;border-radius:11px;background:%3;}"
               "#chatTitleBar QToolButton:hover{border-color:%4;background:%5;}"
               "#chatBody{background:%6;border:1px solid %2;border-top:none;}"
               "#chatBody QScrollArea, #chatBody QScrollArea > QWidget > QWidget{background:transparent;border:none;}"
               "#chatInputArea{background:%7;border-top:1px solid %8;}"
               "#chatInput{background:%9;color:%4;border:1px solid %8;border-radius:8px;padding:6px 8px;font-size:14px;font-family:%10;}"
               "#chatInput:focus{border:1px solid %4;}"
               "QLabel#chatNoteLabel{color:%11;background:transparent;}"
               "QLabel#chatMsgBy{color:%11;font-size:11px;font-weight:600;background:transparent;}")
        .arg(skinRgba(t.sheetHi), skinRgba(t.ruleHi), psDown(t.keyTop, t.keyFoot), t.ink.name(),
             psDown(t.keyHotTop, t.keyHotFoot), psDown(t.sheetHi, t.sheet, 0.4), QStringLiteral("transparent"), skinRgba(t.rule), skinRgba(t.well))
        .arg(face(), skinRgba(t.muted));
  }

  QString playStencilPlacementActiveSheet() {
    const PsTokens& t = playStencilTokensNow();
    return QStringLiteral("background:%1;border:1px solid %2;border-radius:11px;").arg(psDown(t.litTop, t.litFoot), t.ink.name());
  }

  Palette playStencilPalette(bool dark) {
    static FacePalettes kept;
    const QColor accent = skinAccentOr(QString());
    return kept.of(dark, accent.rgb(), [&accent, dark] {
      const PsTokens t = playStencilTokens(accent, psIsPale(accent.name()), dark);
      Palette p = stencil::gui::unskinnedPalette(dark, accent.name());
      p.bgPage = p.bgContainer = p.bgCanvas = t.mid;
      p.bgControls = p.bgSelPanel = rwOver(t.glassTop, t.mid);
      p.borderMain = p.borderCanvas = p.borderSel = rwOver(t.rule, t.mid);
      p.textMain = p.textSelBtn = p.inputText = p.textKey = t.ink;
      p.textSelLabel = p.textMuted = rwOver(t.muted, t.mid);
      p.bgSelBtn = rwOver(t.keyTop, t.mid);
      p.bgSelBtnHov = rwOver(t.keyHotTop, t.mid);
      p.inputBg = rwOver(t.well, t.mid);
      p.danger = t.danger;
      p.warning = t.warning;
      p.disabledText = rwOver(t.dim, t.mid);
      p.onAccent = t.pale && !dark ? t.ink : t.deep;
      return p;
    });
  }

}  // namespace stencil::support
