#include "sheet.hpp"

#include "../aqua/still.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/SkinTraits.hpp"
#include "../skin/skinSheet.hpp"
#include "../swatch/tileRows.hpp"

#include <QHash>

#include <cstring>

namespace stencil::support {

  using stencil::gui::Palette;

  namespace {
    const QString& overlayTemplate() {
      static const QString tpl = stencil::gui::readStylesheet(QStringLiteral("feelstencil"));
      return tpl;
    }
    QString face() { return QStringLiteral(R"("Segoe UI", "Selawik", "Helvetica Neue", Arial, sans-serif)"); }   // tokens.css --fl-face
    QString pane(const FlTokens& t) {
      return QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %2)").arg(t.paneTop.name(), t.paneFoot.name());
    }
    // tokens.css --fl-pivot-wash: white to grey on the dark face, dark grey on the light one.
    QString pivotWash(const FlTokens& t) {
      return t.dark ? QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0.35 #ffffff, stop:1 #c8c8c8)")
                    : QStringLiteral("qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0.3 #5c5c5c, stop:1 #2e2e2e)");
    }
    QColor page(const FlTokens& t) { return t.dark ? QColor("#2c2c2c") : QColor("#b4b4b4"); }   // tokens.css --bg-page
    const char* DANGER_TILE = "qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #e5484d, stop:0.72 #b3261e)";
  }  // namespace

  QString flTile(const FlTokens& t, bool lit) {
    if (!lit) return t.tile.name();
    return QStringLiteral("qlineargradient(x1:1, y1:0, x2:0, y2:1, stop:0 %1, stop:0.32 %2, stop:1 %2)").arg(flShine(t.tile).name(), t.tile.name());
  }

  FlTokens feelStencilTokensFor(bool dark, const QString& accentKey) { return feelStencilTokens(skinAccentOr(accentKey), dark); }

  QString feelStencilOverlay(bool dark, const QString& accentKey) {
    const FlTokens t = feelStencilTokensFor(dark, accentKey);
    const QHash<QString, QString> values{
        {"%FL_PAGE%", page(t).name()}, {"%FL_TILE%", flTile(t)}, {"%FL_TILE_LIT%", flTile(t, true)}, {"%FL_ON_TILE%", t.onTile.name()},
        {"%FL_HI%", t.tileHi.name()}, {"%FL_BASE%", t.tileBase.name()}, {"%FL_LO%", t.tileLo.name()}, {"%FL_INK%", t.ink.name()},
        {"%FL_MUTED%", skinRgba(t.muted)}, {"%FL_DIM%", skinRgba(t.dim)}, {"%FL_PIVOT%", t.pivot.name()}, {"%FL_PIVOT_WASH%", pivotWash(t)}, {"%FL_RULE%", skinRgba(t.rule)},
        {"%FL_RULE_HI%", skinRgba(t.ruleHi)}, {"%FL_FAINT%", skinRgba(t.faint)}, {"%FL_WELL%", skinRgba(t.well)},
        {"%FL_SHEET%", skinRgba(t.sheet)}, {"%FL_PANE%", pane(t)}, {"%FL_MENU%", skinRgba(t.menu)}, {"%FL_ROW_HOT%", skinRgba(t.rowHot)},
        {"%FL_ROW_POINTED%", skinRgba(t.rowPointed)}, {"%FL_SCRIM%", skinRgba(t.scrim)}, {"%FL_RIM%", skinRgba(t.rim)},
        {"%FL_DEAD_BG%", skinRgba(t.tileDim)}, {"%FL_DEAD_INK%", skinRgba(t.disabledText)},
        {"%FL_DANGER%", t.danger.name()},
        {"%FL_OUTLINE%", skinRgba(QColor(t.ink.red(), t.ink.green(), t.ink.blue(), 64))},   // --ui-outline: --text-main at 25%
        {"%FL_DANGER_TILE%", QString::fromLatin1(DANGER_TILE)}, {"%FL_TICK%", checkTickPath(Qt::white)},
        {"%FL_SUB_ARROW%", subMenuArrowPath(t.ink)}, {"%FL_CARET%", caretImagePath(t.onTile)}, {"%FL_CARET_DEAD%", caretImagePath(t.disabledText)}, {"%FL_CARET_FIELD%", caretImagePath(t.muted)}, {"%FL_SUB_ARROW_HOT%", subMenuArrowPath(t.onTile)},
        {"%MENU_PAD_R%", QString::number(CTX_ROW_RIGHT_PAD_PX)},
        {"%MENU_PAD_R_IN%", QString::number(CTX_ROW_RIGHT_PAD_PX - 1)}, {"%FL_FACE%", face()}};
    return stencil::gui::fillStylesheetTokens(overlayTemplate(), values) + accentRowTileSheet();
  }

  QString buildFeelStencilStylesheet(bool dark, const QString& accentKey) {
    setSkinAccent(stencil::gui::accentPrimary(accentKey));
    return withoutHover(stencil::gui::buildStylesheet(dark, accentKey)) + feelStencilOverlay(dark, accentKey);
  }

  QColor feelStencilToken(const char* css, bool dark) {
    static const std::pair<const char*, QColor FlTokens::*> ALIASES[] = {
        {"--accent-2", &FlTokens::tileHi}, {"--on-accent", &FlTokens::onTile}, {"--dust-ink", &FlTokens::ink},
        {"--dust-accent", &FlTokens::tileBase}, {"--dust-accent-alt", &FlTokens::tileHi}, {"--bg-coord-even", &FlTokens::faint},
        {"--bg-coord-hover", &FlTokens::rowHot}, {"--bg-coord-th", &FlTokens::sheet}, {"--bg-tooltip", &FlTokens::menu},
        {"--bg-tt-th", &FlTokens::tileBase}, {"--bg-tt-td", &FlTokens::menu}, {"--bg-sel-panel", &FlTokens::sheet},
        {"--bg-keywords", &FlTokens::well}, {"--border-main", &FlTokens::rule}, {"--border-canvas", &FlTokens::rule},
        {"--border-coord", &FlTokens::rule}, {"--border-tooltip", &FlTokens::ruleHi}, {"--border-sel", &FlTokens::rule},
        {"--bg-sel-btn", &FlTokens::tileBase}, {"--bg-sel-btn-hov", &FlTokens::tileHi}, {"--text-sel-btn", &FlTokens::onTile},
        {"--border-hint", &FlTokens::rule}, {"--text-main", &FlTokens::ink}, {"--text-label", &FlTokens::ink},
        {"--text-muted", &FlTokens::muted}, {"--section-title", &FlTokens::pivot}, {"--settings-title", &FlTokens::ink},
        {"--settings-label", &FlTokens::muted}, {"--text-info", &FlTokens::muted}, {"--text-coord-h3", &FlTokens::pivot},
        {"--text-sel-label", &FlTokens::muted}, {"--text-shortcut", &FlTokens::muted}, {"--text-key", &FlTokens::ink},
        {"--text-empty", &FlTokens::muted}, {"--project-name-fg", &FlTokens::ink}, {"--text-tooltip", &FlTokens::ink},
        {"--text-tt-header", &FlTokens::onTile}, {"--input-bg", &FlTokens::well}, {"--input-text", &FlTokens::ink},
        {"--danger", &FlTokens::danger}, {"--success", &FlTokens::success}, {"--warning", &FlTokens::warning},
        {"--disabled-bg", &FlTokens::tileDim}, {"--disabled-text", &FlTokens::disabledText}, {"--sb-thumb", &FlTokens::ruleHi},
        {"--sb-thumb-hover", &FlTokens::tileBase}, {"--sb-thumb-active", &FlTokens::tileLo}, {"--resizer-grip", &FlTokens::ruleHi}};
    const FlTokens& t = feelStencilTokensNow(dark);
    if (!std::strcmp(css, "--bg-page")) return page(t);
    for (const char* clear : {"--bg-container", "--bg-controls", "--bg-info", "--bg-coord-panel", "--bg-coord-table", "--bg-drop-hint"})
      if (!std::strcmp(css, clear)) return QColor(0, 0, 0, 0);
    return skinAlias(ALIASES, t, css);
  }

  bool feelStencilBubbleColors(const QString& objectName, QColor& fill, QColor& border) {
    const FlTokens& t = feelStencilTokensNow();
    border = t.rule;
    if (objectName == QLatin1String("chatCardUser")) { fill = t.tileBase; border = fill; }
    else if (objectName == QLatin1String("chatCardAssistant")) fill = rwOver(t.faint, t.paneTop);
    else if (objectName == QLatin1String("chatCardError")) { fill = QColor(198, 40, 40, 36); border = t.danger; }
    else return false;
    return true;
  }

  QString feelStencilChatCardSheet(bool swapped) {
    const FlTokens& t = feelStencilTokensNow();
    return QStringLiteral(
               "#chatCardUser{background:%1;border:0;border-radius:0;}"
               "#chatCardUser QLabel{color:%2;background:transparent;}"
               "#chatCardAssistant, #chatResult, #chatCardMuted{background:%3;border:1px solid %4;border-%8:3px solid %5;border-radius:0;}"
               "#chatCardError{background:rgba(198,40,40,0.14);border:1px solid %6;border-%8:3px solid %6;border-radius:0;}"
               "#chatCardAssistant QLabel, #chatResult QLabel, #chatCardError QLabel{color:%7;background:transparent;}"
               "#chatCardMuted QLabel{color:%9;background:transparent;}")
        .arg(flTile(t), t.onTile.name(), skinRgba(t.faint), skinRgba(t.rule), t.tileBase.name(), t.danger.name(), t.ink.name())
        .arg(swapped ? "right" : "left", skinRgba(t.muted));
  }

  QString feelStencilChatDockSheet() {
    const FlTokens& t = feelStencilTokensNow();
    return QStringLiteral(
               "#chatTitleBar{background:%1;border:1px solid %2;border-bottom:1px solid %3;border-radius:0;}"
               "#chatTitleBar QToolButton{min-width:21px;max-width:21px;min-height:21px;max-height:21px;padding:0;"
               "border:1px solid transparent;border-radius:0;background:%4;}"
               "#chatTitleBar QToolButton:hover{background:%5;}"
               "#chatBody{background:%1;border:1px solid %2;border-top:none;border-radius:0;}"
               "#chatBody QScrollArea, #chatBody QScrollArea > QWidget > QWidget{background:transparent;border:none;}"
               "#chatInputArea{background:transparent;border-top:1px solid %3;}"
               "#chatInput{background:%6;color:%7;border:1px solid %2;border-radius:0;padding:6px 8px;font-size:14px;font-family:%8;}"
               "#chatInput:focus{border:1px solid %9;}")
        .arg(pane(t), skinRgba(t.ruleHi), skinRgba(t.rule), flTile(t), flTile(t, true), skinRgba(t.well), t.ink.name(), face(),
             t.tileBase.name()) +
           QStringLiteral(
               "QLabel#chatNoteLabel{color:%1;background:transparent;}"
               "QLabel#chatMsgBy{color:%1;font-size:11px;font-weight:600;background:transparent;}")
               .arg(skinRgba(t.muted));
  }

  QString feelStencilPlacementActiveSheet() {
    const FlTokens& t = feelStencilTokensNow();
    // tiles.css .chat-dock-btn-active: border transparent, its white frame the lift's --fl-chosen.
    return QStringLiteral("background:%1;border:1px solid transparent;border-radius:0;").arg(flTile(t, true));
  }

  Palette feelStencilPalette(bool dark) {
    static FacePalettes kept;
    const QColor accent = skinAccentOr(QString());
    return kept.of(dark, accent.rgb(), [&accent, dark] {
      const FlTokens t = feelStencilTokens(accent, dark);
      Palette p = stencil::gui::unskinnedPalette(dark, accent.name());
      p.bgPage = p.bgContainer = p.bgCanvas = page(t);
      p.bgControls = p.bgSelPanel = rwOver(t.sheet, page(t));
      p.borderMain = p.borderCanvas = p.borderSel = rwOver(t.rule, page(t));
      p.textMain = p.inputText = p.textKey = t.ink;
      p.textSelBtn = t.onTile;
      p.textSelLabel = p.textMuted = rwOver(t.muted, p.bgControls);
      p.bgSelBtn = t.tileBase;
      p.bgSelBtnHov = t.tileHi;
      p.inputBg = rwOver(t.well, p.bgControls);
      p.danger = t.danger;
      p.warning = t.warning;
      p.disabledText = rwOver(t.dim, p.bgControls);
      p.onAccent = t.onTile;
      return p;
    });
  }

}  // namespace stencil::support
