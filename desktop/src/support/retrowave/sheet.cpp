#include "sheet.hpp"

#include "tokens.hpp"
#include "../aqua/still.hpp"
#include "../skinPrefs.hpp"

#include <QHash>

#include <cstring>

namespace stencil::support {

  using stencil::gui::Palette;

  namespace {
    const QString& overlayTemplate() {
      static const QString tpl = stencil::gui::readStylesheet(QStringLiteral("retrowave"));
      return tpl;
    }

    QString rgba(const QColor& c) {
      return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alphaF(), 0, 'f', 3);
    }

    QColor skinAccentOr(const QString& accentKey) {
      return accentKey.isEmpty() ? (skinAccent().isValid() ? skinAccent() : QColor(stencil::gui::DEFAULT_ACCENT_HEX))
                                 : stencil::gui::accentPrimary(accentKey);
    }
  }  // namespace

  QString retrowaveOverlay(bool dark, const QString& accentKey) {
    const RetrowaveTokens t = retrowaveTokens(skinAccentOr(accentKey), dark);
    const QHash<QString, QString> values{
        {"%RW_A%", t.a.name()}, {"%RW_B%", t.b.name()}, {"%RW_D%", t.d.name()},
        {"%RW_NIGHT%", t.night.name()}, {"%RW_DEEP%", t.deep.name()}, {"%RW_PANEL%", t.panel.name()},
        {"%RW_RAISE%", t.raise.name()}, {"%RW_EDGE%", t.edge.name()}, {"%RW_INK%", t.ink.name()},
        {"%RW_MUTED%", t.muted.name()}, {"%RW_TILE%", t.tile.name()}, {"%RW_DANGER%", t.danger.name()},
        // backdrop.css .controls-wrapper: the night at 85% over the sky.
        {"%RW_BAR%", rgba(rwAlpha(t.night, 0.85))},
        // tiles.css: a field's tube at rest (30% + 40% lit), a dead control's (the muted at 55%).
        {"%RW_FIELD_EDGE%", rgba(rwAlpha(t.a, 0.7))}, {"%RW_DEAD%", rgba(rwAlpha(t.muted, 0.55))}, {"%RW_SEP%", rgba(rwAlpha(t.a, 0.7))},
        {"%RW_TAB_ON%", rwMix(t.a, 0.26, t.tile).name()}, {"%RW_TILE_HOT%", rwMix(t.a, 0.18, t.tile).name()},   // tiles.css .coord-tab.active: 26% of the neon on the tile
        // glow.css menu rows: the accent at 20%; windows.css: a header's line at 55%, the overlay's veil the night at 55%.
        {"%RW_ROW%", rgba(rwAlpha(t.a, 0.2))}, {"%RW_RULE%", rgba(rwAlpha(t.a, 0.55))}, {"%RW_VEIL%", rgba(rwAlpha(t.night, 0.55))},
        {"%RW_INK_LINE%", t.inkLine.name()}, {"%RW_TITLE%", (dark ? t.ink : t.inkLine).name()},
        {"%MENU_PAD_R%", QString::number(stencil::gui::MENU_ITEM_RIGHT_PAD_PX)}};
    return stencil::gui::fillStylesheetTokens(overlayTemplate(), values);
  }

  QString buildRetrowaveStylesheet(bool dark, const QString& accentKey) {
    setSkinAccent(stencil::gui::accentPrimary(accentKey));
    // The app sheet's hover fills would cover the painted tiles: the overlay states each hover itself.
    return withoutHover(stencil::gui::buildStylesheet(dark, accentKey)) + retrowaveOverlay(dark, accentKey);
  }

  QColor retrowaveToken(const char* css, bool dark) {
    const RetrowaveTokens& t = retrowaveTokensNow(dark);
    // Every base token tokens.css re-points at the trio and the face (its dark rows; the day face shares the names).
    static const std::pair<const char*, QColor RetrowaveTokens::*> ALIASES[] = {
        {"--accent-2", &RetrowaveTokens::b}, {"--dust-ink", &RetrowaveTokens::ink},
        {"--dust-accent", &RetrowaveTokens::b}, {"--dust-accent-alt", &RetrowaveTokens::d},
        {"--bg-page", &RetrowaveTokens::night}, {"--bg-container", &RetrowaveTokens::night},
        {"--bg-controls", &RetrowaveTokens::night}, {"--bg-info", &RetrowaveTokens::deep},
        {"--bg-coord-panel", &RetrowaveTokens::night}, {"--bg-coord-table", &RetrowaveTokens::deep},
        {"--bg-coord-even", &RetrowaveTokens::panel}, {"--bg-coord-hover", &RetrowaveTokens::raise},
        {"--bg-coord-th", &RetrowaveTokens::raise}, {"--bg-tooltip", &RetrowaveTokens::deep},
        {"--bg-tt-th", &RetrowaveTokens::raise}, {"--bg-tt-td", &RetrowaveTokens::deep},
        {"--bg-sel-panel", &RetrowaveTokens::panel}, {"--bg-drop-hint", &RetrowaveTokens::deep},
        {"--bg-keywords", &RetrowaveTokens::deep}, {"--border-main", &RetrowaveTokens::edge},
        {"--border-canvas", &RetrowaveTokens::edge}, {"--border-coord", &RetrowaveTokens::edge},
        {"--border-tooltip", &RetrowaveTokens::a}, {"--border-sel", &RetrowaveTokens::edge},
        {"--bg-sel-btn", &RetrowaveTokens::raise}, {"--bg-sel-btn-hov", &RetrowaveTokens::edge},
        {"--text-sel-btn", &RetrowaveTokens::ink}, {"--border-hint", &RetrowaveTokens::edge},
        {"--text-main", &RetrowaveTokens::ink}, {"--text-label", &RetrowaveTokens::ink},
        {"--text-muted", &RetrowaveTokens::muted}, {"--section-title", &RetrowaveTokens::a},
        {"--settings-title", &RetrowaveTokens::ink}, {"--settings-label", &RetrowaveTokens::ink},
        {"--text-info", &RetrowaveTokens::ink}, {"--text-coord-h3", &RetrowaveTokens::a},
        {"--text-sel-label", &RetrowaveTokens::ink}, {"--text-shortcut", &RetrowaveTokens::muted},
        {"--text-key", &RetrowaveTokens::d}, {"--text-empty", &RetrowaveTokens::muted},
        {"--project-name-fg", &RetrowaveTokens::ink}, {"--text-tooltip", &RetrowaveTokens::ink},
        {"--text-tt-header", &RetrowaveTokens::a}, {"--input-bg", &RetrowaveTokens::deep},
        {"--input-text", &RetrowaveTokens::ink}, {"--warning", &RetrowaveTokens::d},
        {"--disabled-bg", &RetrowaveTokens::panel}, {"--sb-track", &RetrowaveTokens::deep},
        {"--sb-thumb", &RetrowaveTokens::edge}, {"--sb-thumb-hover", &RetrowaveTokens::a},
        {"--sb-thumb-active", &RetrowaveTokens::b}, {"--resizer-grip", &RetrowaveTokens::edge},
        {"--danger", &RetrowaveTokens::danger}, {"--success", &RetrowaveTokens::success}};
    for (const auto& [name, member] : ALIASES)
      if (std::strcmp(name, css) == 0) return t.*member;
    return QColor();
  }

  // tokens.css re-points the base tokens at the trio and the face: a Palette per face and accent, built once.
  Palette retrowavePalette(bool dark) {
    static Palette palettes[2];
    static QRgb accents[2] = {0, 0};
    static bool built[2] = {false, false};
    const int face = dark ? 1 : 0;
    const QColor accent = skinAccentOr(QString());
    if (built[face] && accents[face] == accent.rgb()) return palettes[face];
    const RetrowaveTokens& t = retrowaveTokensNow(dark);
    Palette p = stencil::gui::unskinnedPalette(dark, accent.name());
    p.bgPage = p.bgCanvas = p.bgContainer = p.bgControls = t.night;
    p.bgSelPanel = t.panel;
    p.borderMain = p.borderCanvas = p.borderSel = t.edge;
    p.textMain = p.textSelLabel = p.textSelBtn = p.inputText = t.ink;
    p.textMuted = t.muted;
    p.bgSelBtn = t.raise;
    p.bgSelBtnHov = t.edge;
    p.textKey = t.d;
    p.inputBg = t.deep;
    p.bgCoordHover = t.raise;
    p.danger = t.danger;
    p.warning = t.d;
    p.disabledText = t.disabledText;
    p.neon = t.a;
    p.neonPanel = t.panel;
    p.neonTile = t.tile;
    palettes[face] = p;
    accents[face] = accent.rgb();
    built[face] = true;
    return p;
  }

}  // namespace stencil::support
