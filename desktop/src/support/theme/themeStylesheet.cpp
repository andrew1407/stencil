#include "theme.hpp"
#include "themeTokens.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../skinPrefs.hpp"
#include "../sheets/artCache.hpp"
#include "../skin/skinSheet.hpp"
#include <QFile>
#include <QHash>
#include <QPainter>
#include <QRegularExpression>
#ifdef Q_OS_LINUX
#endif

// A pre-main caller (tipContent.cpp's static initializer) can run before the resource's
// own global initializer, so force registration on first read.
static void ensureAppResources() { Q_INIT_RESOURCE(app); }

namespace stencil::gui {

  namespace {
    // tests/pins/stylesheets.txt hashes the finished sheet, whitespace included.
    const QString& stylesheetTemplate() {
      static const QString tpl = readStylesheet(QStringLiteral("app"));
      return tpl;
    }
  }  // namespace

  // The order is the cascade: a later piece wins its twin at equal weight. Every other skin's folder is the five tile pieces.
  QStringList stylesheetPieces(const QString& sheet) {
    static const QHash<QString, QStringList> order = {
        {"app", {"shell", "selectedLine", "toolButtons", "menus", "buttons", "fields", "dock",
                 "lists", "modals", "dialogs", "console", "overlays", "narrow"}},
        {"webcore", {"chrome", "menus", "fields", "chat", "checks", "tables", "windows",
                     "scrollbars", "notices"}},
        {"aqua", {"chrome", "fields", "menus", "windows", "scrollbars"}},
        {"box", {"disabled"}}};
    if (const auto it = order.constFind(sheet); it != order.constEnd()) return *it;
    if (support::skinNamed(sheet)) return {"chrome", "tiles", "fields", "windows", "scrollbars"};
    return {};
  }

  QString readStylesheet(const QString& sheet) {
    ensureAppResources();
    QByteArray joined;
    for (const QString& piece : stylesheetPieces(sheet)) {
      QFile f(":/qss/" + sheet + '/' + piece + ".qss");
      if (!f.open(QIODevice::ReadOnly)) return QString();
      joined += f.readAll();
    }
    return QString::fromUtf8(joined);
  }

  QString fillStylesheetTokens(const QString& tpl, const QHash<QString, QString>& values) {
    static const QRegularExpression token(QStringLiteral("%[A-Z0-9_]+%"));
    QString out;
    out.reserve(tpl.size() + 2048);
    int pos = 0;
    QRegularExpressionMatchIterator it = token.globalMatch(tpl);
    while (it.hasNext()) {
      const QRegularExpressionMatch m = it.next();
      const auto v = values.constFind(m.captured(0));
      if (v == values.constEnd()) continue;
      out.append(QStringView(tpl).mid(pos, m.capturedStart() - pos));
      out.append(*v);
      pos = m.capturedEnd();
    }
    out.append(QStringView(tpl).mid(pos));
    return out;
  }

  namespace {
    // A raw token the skin repaints (browser: a skin's tokens.css re-points the base tokens) reads the skin's.
    QColor skinned(const char* css, bool dark, const QColor& plain) {
      const QColor v = support::skinLook().token(css, dark);
      return v.isValid() ? v : plain;
    }

    // QSS has no color-mix: the browser's translucent accent hovers are alpha over the surface.
    QString rgbaOf(const QColor& q, double a) {
      return QString("rgba(%1,%2,%3,%4)").arg(q.red()).arg(q.green()).arg(q.blue()).arg(a, 0, 'f', 3);
    }
    // A skin's cleared token is transparent: name() dropped its alpha and painted it black (user report).
    QString css(const QColor& q) { return q.alpha() == 255 ? q.name() : rgbaOf(q, q.alphaF()); }

    // The buttons, the accent's tints and rings, success and danger.
    QHash<QString, QString> accentTokens(const Palette& p, bool dark) {
      const QColor accent2 = p.textKey;  // the derived hover/active accent shade
      // Browser --success, lifted toward the light on dark like the reds are; --success-cta is
      // the deeper green the one filled GO button wears, so white ink reads on it.
      const QColor success = skinned("--success", dark, themeToken("--success", dark));
      const QColor successCta = themeToken("--success-cta", dark);
      return {
          {"%BTN_FLAT%", css(dark ? p.bgContainer.lighter(112) : p.bgContainer.darker(103))},
          // Geometry the code measures against (theme.hpp) — interpolated, never retyped.
          {"%MENU_PAD_R%", QString::number(MENU_ITEM_RIGHT_PAD_PX)},
          {"%ROW_RADIUS%", support::rowRadiusCss(support::Skin::DEFAULT)},
          {"%SEP_W%", QString::number(DOCK_SEPARATOR_PX)},
          {"%CHAT_GAP%", QString::number(CHAT_PAGE_GAP_PX)},
          {"%FACE_PAD_X%", QString::number(FACE_PAD_X_PX)},
          {"%ON_ACCENT%", css(p.onAccent)},   // theme.hpp onAccentInk
          {"%ACCENT_SOFT2%", rgbaOf(p.accent, dark ? 0.30 : 0.20)}, {"%ACCENT_SOFT%", rgbaOf(p.accent, dark ? 0.18 : 0.11)},
          {"%ACCENT_TINT%", rgbaOf(p.accent, 0.14)}, {"%ACCENT_ROW%", rgbaOf(p.accent, 45.0 / 255)}, {"%DISABLED_FACE%", css(themeToken("--disabled-bg", dark))},
          {"%ACCENT_PICK%", rgbaOf(p.accent, 0.18)},   // browser color-mix(var(--accent) 18%, transparent)
          {"%ACCENT_RING%", rgbaOf(p.accent, 0.45)}, {"%ACCENT_HALO%", rgbaOf(p.accent, 0.25)},
          // A quarter of the control's own ink: light-grey on light, dark-grey on dark.
          {"%UI_OUTLINE%", rgbaOf(p.textMain, 0.25)},
          {"%ACCENT2%", css(accent2)},
          // Browser --danger/--danger-2 (per theme).
          {"%SUCCESS_RING%", rgbaOf(success, 0.55)},
          {"%SUCCESS_CTA%", css(successCta)},
          {"%SUCCESS_CTA2%", css(dark ? successCta.lighter(112) : successCta.darker(108))},
          {"%DANGER2%", dangerHover(dark).name()},
          {"%DANGER%", css(p.danger)},
      };
    }

    // The check's and the radio's pictures, live and disabled, their marks in the accent's ink.
    QHash<QString, QString> checkTokens(const Palette& p) {
      const auto face = [&p](bool isRadio, bool isOn, double opacity) {
        return support::boxFacePath(isRadio, p.accent, isOn ? p.onAccent : QColor(), opacity);
      };
      return {
          {"%BOX_PX%", QString::number(support::BOX_SIDE_PX)},
          {"%TICK_IMG%", support::boxTickPath(p.onAccent)},
          {"%RADIO_OFF%", face(true, false, 1)},
          {"%RADIO_ON%", face(true, true, 1)},
          {"%BOX_DEAD%", face(false, false, support::DEAD_OPACITY)},
          {"%BOX_DEAD_ON%", face(false, true, support::DEAD_OPACITY)},
          {"%RADIO_DEAD%", face(true, false, support::DEAD_OPACITY)},
          {"%RADIO_DEAD_ON%", face(true, true, support::DEAD_OPACITY)},
      };
    }

    // The surfaces, the selection panel, the coordinate table, hints, tooltips and text.
    QHash<QString, QString> surfaceTokens(const Palette& p, bool dark) {
      const QColor disabledBg = dark ? p.bgControls : p.bgContainer.darker(108);
      const QColor caretDim = mixSrgb(p.textMuted, disabledBg, 0.55);
      const QColor sbThumb = canvasScrollThumb(dark);
      // Browser --bg-drop-hint/--border-hint. NB: CSS color-mix(accent P%, base) == mixSrgb(base, accent, P).
      const QColor dropHintBg = skinned("--bg-drop-hint", dark, dark ? mixSrgb(p.bgPage, p.accent, 0.16)
                                                               : mixSrgb(QColor(Qt::white), p.accent, 0.09));
      // Browser --bg-keywords: the keywords well's NEUTRAL fill; the accent is its border.
      const QString keywordsBg = skinned("--bg-keywords", dark, themeToken("--bg-keywords", dark)).name();
      const QColor dropHintBorder = skinned("--border-hint", dark, dark ? mixSrgb(QColor("#2a2a2a"), p.accent, 0.50)
                                                                   : mixSrgb(QColor(Qt::white), p.accent, 0.35));
      // Browser --border-tooltip.
      const QColor borderTooltip = skinned("--border-tooltip", dark, themeToken("--border-tooltip", dark));
      // Browser --bg-info.
      const QColor bgInfo = skinned("--bg-info", dark, infoBackground(dark));
      return {
          // Browser --bg-sel-panel / --border-sel / --text-sel-label. Routed through the
          // Palette: a raw sRGB literal reads over-saturated on a wide-gamut (P3) display.
          {"%SEL_BG%", css(p.bgSelPanel)},
          {"%SEL_BORDER%", css(p.borderSel)},
          {"%SEL_LABEL%", css(p.textSelLabel)},
          {"%SEL_BTN_TEXT%", css(p.textSelBtn)},
          {"%SEL_BTN_HOV%", css(p.bgSelBtnHov)},
          {"%SEL_BTN%", css(p.bgSelBtn)},
          // Browser layout.css .deselect-btn orange, display-space converted for the same reason.
          {"%DESELECT_BG%", css(p.bgSelBtn)},
          {"%DESELECT_HOVER%", css(p.bgSelBtnHov)},
          {"%DISABLED_BG%", css(disabledBg)},
          {"%BG_PAGE%", css(p.bgPage)}, {"%BG_CANVAS%", css(p.bgCanvas)},
          {"%BG_CONTAINER%", css(p.bgContainer)},
          {"%BG_CONTROLS%", css(p.bgControls)},
          {"%BG_COORD_HOVER%", css(p.bgCoordHover)},
          {"%BG_ROW_HOVER_SOFT%", css(mixSrgb(p.bgContainer, p.bgCoordHover, 0.5))},
          // Browser --bg-coord-even / --text-info (`inherit` on light = the main ink).
          {"%BG_COORD_EVEN%", css(skinned("--bg-coord-even", dark, themeToken("--bg-coord-even", dark)))},
          {"%BG_COORD_TABLE%", css(skinned("--bg-coord-table", dark, themeToken("--bg-coord-table", dark)))},
          {"%BORDER_COORD%", css(skinned("--border-coord", dark, themeToken("--border-coord", dark)))},
          {"%TEXT_COORD_H3%", css(skinned("--text-coord-h3", dark, themeToken("--text-coord-h3", dark)))},
          {"%TEXT_INFO%", css(skinned("--text-info", dark, dark ? themeToken("--text-info", dark) : p.textMain))},
          {"%BG_INFO%", css(bgInfo)},
          {"%BG_DROP_HINT%", css(dropHintBg)},
          {"%BG_KEYWORDS%", keywordsBg},
          {"%BORDER_HINT%", css(dropHintBorder)},
          {"%BORDER_TOOLTIP%", css(borderTooltip)}, {"%TEXT_TOOLTIP%", css(skinned("--text-tooltip", dark, themeToken("--text-tooltip", dark)))},
          {"%BORDER_CANVAS%", css(p.borderCanvas)},
          {"%BORDER%", css(p.borderMain)},
          {"%SB_THUMB%", css(sbThumb)},
          {"%TEXT%", css(p.textMain)}, {"%SETTINGS_TITLE%", css(themeToken("--settings-title", dark))}, {"%SETTINGS_LABEL%", css(themeToken("--settings-label", dark))},
          {"%CARET_DIM%", support::caretImagePath(caretDim)},
          {"%CARET%", support::caretImagePath(p.textMuted)},
          {"%MUTED%", css(p.textMuted)},
          {"%WARNING%", css(p.warning)},
          {"%SECTIONTITLE%", rgbaOf(p.textMain, 0.62)},
          {"%DISABLED_TEXT%", css(p.disabledText)},
          {"%ACCENT%", css(p.accent)},
          {"%INPUT_BG%", css(p.inputBg)},
          {"%INPUT_TEXT%", css(p.inputText)}
      };
    }
  }  // namespace

  QString buildStylesheet(bool dark, const QString& accentKey) {
    const Palette p = themePalette(dark, accentKey);
    QHash<QString, QString> tokens = accentTokens(p, dark);
    tokens.insert(checkTokens(p));
    tokens.insert(surfaceTokens(p, dark));
    // Tracks browser/css. The sheet is the pieces under resources/qss/app/; only its %TOKEN% values are
    // computed here and filled in ONE pass — previewAccent() rebuilds it per hovered accent row.
    static const QString disabledBoxes = readStylesheet(QStringLiteral("box"));
    const QString sheet = support::skinTraits().hasOwnChecks ? stylesheetTemplate() : stylesheetTemplate() + disabledBoxes;
    return fillStylesheetTokens(sheet, tokens);
  }
}

