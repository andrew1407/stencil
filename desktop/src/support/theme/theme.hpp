#pragma once
#include "accentDefaults.hpp"
#include "colorMix.hpp"   // mixSrgb / blendColors, used with everything below
#include <QColor>
#include <QHash>
#include <QPalette>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <functional>
#include <utility>
#include <vector>

// Light / dark theming: a direct port of the CSS custom properties in browser/css/theme.css.
namespace stencil::gui {

  // Field names mirror the CSS vars.
  struct Palette {
    QColor bgPage;       // --bg-page          (window backdrop)
    QColor bgCanvas;     // the canvas viewport's ground: bgPage, unless a skin gives the canvas its own
    QColor bgContainer;  // --bg-container
    QColor bgControls;   // --bg-controls      (toolbar / menus)
    QColor bgSelPanel;   // --bg-sel-panel     (selection dock)
    QColor borderMain;   // --border-main
    QColor borderCanvas; // --border-canvas
    QColor borderSel;    // --border-sel
    QColor textMain;     // --text-main
    QColor textMuted;    // --text-muted
    QColor textSelLabel; // --text-sel-label
    QColor bgSelBtn;     // --bg-sel-btn       (the bar's own amber buttons)
    QColor bgSelBtnHov;  // --bg-sel-btn-hov
    QColor textSelBtn;   // --text-sel-btn     (their glyph/label — per theme, see theme.css)
    QColor textKey;      // --text-key         (shortcut keys)
    QColor inputBg;      // --input-bg
    QColor inputText;    // --input-text
    QColor accent;       // --bg-coord-th      (primary / table header — brand violet)
    QColor danger;       // --danger           (errors; lifted on dark, like the CSS)
    QColor selGlow;      // DEFAULT_VISUALS.selGlowColor
    QColor hoverRing;    // DEFAULT_VISUALS.hoverRingColor
    QColor bgCoordHover; // --bg-coord-hover   (neutral row-hover tint, e.g. .ctx-item:hover —
                         // NOT accent-tinted; a fixed light/dark gray the same across accents)
    QColor warning;      // --warning          (a tooltip's disabled-reason line: .tip-note)
    QColor disabledText; // --disabled-text    (a dead control's label AND its glyph)
    // --on-accent: derived in themePalette(), not in the tables below.
    QColor onAccent;
    // A neon skin's light (retrowave --rw-a), its panel (--rw-panel) and tile (--rw-tile); invalid under any other.
    QColor neon, neonPanel, neonTile;
  };

  // Mirrors the browser (accents.js) / extension (logo/accent.js) data-accent presets.
  struct AccentPreset {
    QString key;
    QString label;
    QString hex;
  };

  // Display order; the first (violet) is the default.
  const std::vector<AccentPreset>& accentPresets();

  // Defaults to violet for unknown keys.
  QColor accentPrimary(const QString& accentKey);

  // Mirrors browser accents.js needsDarkGlyph / extension logo/accent.js — all three flip on the same accents.
  bool accentNeedsDarkGlyph(const QColor& accent);

  QColor onAccentInk(const QColor& accent);

  // Named themePalette, not palette, to avoid shadowing QWidget::palette().
  Palette themePalette(bool dark, const QString& accentKey = DEFAULT_ACCENT_KEY);
  // theme.css's own tokens whatever skin is worn: the CLI stage is a terminal, never skinned.
  Palette unskinnedPalette(bool dark, const QString& accentKey = DEFAULT_ACCENT_KEY);

  // --bg-info: not in Palette, but the connections rows build their own sheet.
  QColor infoBackground(bool dark);

  // --danger-2, for a widget that builds its own sheet.
  QColor dangerHover(bool dark);

  // --accent-2: darker in light mode, lighter in dark, at theme.css's own 86/14 · 78/22 ratios.
  QColor accentShade(const QColor& primary, bool dark);

  // QSS geometry the code also measures against — interpolated, so the two cannot drift.
  inline constexpr int MENU_ITEM_RIGHT_PAD_PX = 26;   // QMenu::item right padding
  inline constexpr int DOCK_SEPARATOR_PX = 9;       // QMainWindow::separator width
  inline constexpr int CHAT_PAGE_GAP_PX = 10;       // the window's own separator: page between chat and editor
  inline constexpr int FACE_PAD_X_PX = 6;           // QToolButton#drawFaceBtn side padding
  // The ✎/🎨/✓/✗ chips beside the project name. Browser twin: .name-edit-btn.
  inline constexpr int NAME_CHIP_BOX = 28;
  // Half the box, as .name-edit-btn draws it (28px chip, 14px glyph).
  inline constexpr int NAME_CHIP_GLYPH = 15;

  // The app-wide QMenu paddings are sized for the menu bar and read as dead space in flat icon menus.
  // Aqua's rows are the era's tighter type: 3px over and under, the gel bar running past the word.
  inline QString compactMenuQss(bool aqua = false) {
    return aqua ? QStringLiteral("QMenu::item{padding:3px 18px 3px 6px;}QMenu::icon{padding-left:4px;}")
                : QStringLiteral("QMenu::item{padding:6px 10px 6px 6px;}QMenu::icon{padding-left:4px;}");
  }

  QString buildStylesheet(bool dark, const QString& accentKey = DEFAULT_ACCENT_KEY);

  // One walk over a %TOKEN% template; an unknown token is left alone. A skin's overlay fills its own.
  QString fillStylesheetTokens(const QString& tpl, const QHash<QString, QString>& values);

  // A sheet's resources/qss/<sheet>/ pieces in load order ("app", or the "webcore" overlay), and
  // their joined text — empty when a piece is missing.
  QStringList stylesheetPieces(const QString& sheet);
  QString readStylesheet(const QString& sheet);

  // Browser --sb-thumb; read by the painted bars, since QSS on macOS will not round a QScrollBar handle.
  QColor canvasScrollThumb(bool dark);
  QColor canvasScrollThumbHover(bool dark, const QString& accentKey = DEFAULT_ACCENT_KEY);

  // Set on qApp so native bits follow the theme — needed on Fedora.
  QPalette buildQPalette(bool dark, const QString& accentKey = DEFAULT_ACCENT_KEY);

  // Qt 6.5+ QStyleHints::colorScheme(); mirrors matchMedia('(prefers-color-scheme:dark)').
  bool systemPrefersDark();

  // Told when a late desktop probe (Linux: the portal, then gsettings, asked off the GUI thread's
  // clock) changes systemPrefersDark()'s answer. A listener leaves with its `ctx`.
  class SchemeListeners {
   public:
    void listen(QObject* ctx, std::function<void()> fn);
    void notify();
    int size() const { return static_cast<int>(all.size()); }

   private:
    void evict();
    std::vector<std::pair<QPointer<QObject>, std::function<void()>>> all;
  };
  SchemeListeners& systemSchemeLearned();

  // "dark"->true, "light"->false, anything else -> the OS preference (browser theme toggle).
  bool resolveDark(const QString& mode);

}
