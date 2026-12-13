#pragma once
#include "theme.hpp"
#include <QtGlobal>
#include <QFont>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QVector>
#include <utility>

class QAction;
class QWidget;

// PORT of browser/js/ui/tip/content.js (and extension src/lib/tip/content.js) — keep the
// three rule-for-rule; tests/support/tip/tipContent.headless.cpp runs the browser suite's cases.
namespace stencil::gui {

  struct TipBlock {
    enum class Kind { ROW, BULLET, TEXT, HINT, NOTE, STATUS };
    Kind kind = Kind::TEXT;
    QString term;  // Row only: the bolded left column
    QString text;  // the description (Row) or the whole line (everything else)
  };

  struct Tip {
    QString title;
    QStringList keys;  // combos, already display-formatted ("Ctrl+Z", "⇧⌘Z")
    QVector<TipBlock> blocks;
  };

  // Leads a line that is a status (the pairing actions' "Set up as a host"): bold, in the projects' gold.
  inline const QString STATUS_MARK = QStringLiteral("\u25C9 ");

  // A key combo and nothing else — what a trailing "(…)" must be to become keycaps.
  bool isKeyCombo(const QString& s);

  Tip parseTip(const QString& text);

  // Injectable so both modifier conventions (⌥⇧⌃⌘ vs spelled) are testable anywhere.
  constexpr bool ON_MAC =
#ifdef Q_OS_MACOS
      true;
#else
      false;
#endif

  // Empty when there is nothing to show. `font` must be the type the tip is DRAWN with:
  // null = QToolTip::font(), wrong for AppTooltip whose body draws in the app font.
  QString renderTip(const QString& text, const Palette& pal, bool mac = ON_MAC,
                    const QFont* font = nullptr);

  // Marker on every painted keycap <img>; the "+" carries its own and never shakes.
  inline constexpr const char* KEYCAP_CLASS = "stencil-tip-key";
  inline constexpr const char* JOINER_CLASS = "stencil-tip-plus";
  bool hasKeycaps(const QString& richText);

  // Same boxes with every keycap FACE blanked — diffing the two is how appTooltip finds the caps.
  QString blankKeycaps(const QString& richText);

  // What a rich tip draws, as text: tags gone, entities decoded, a table row one line, a keycap its key.
  QString tipPlainText(const QString& richText);
  // Qt reads the raw toolTip() as the accessible description (macOS Hover Text, VoiceOver): a rich
  // tip gets its plain text there instead. A description set by anyone else is left alone.
  void syncTipDescription(QWidget* w);

  // Call once at startup and again on a theme change. Idempotent.
  void setTooltipPalette(const Palette& pal);

  // The PLAIN tooltip, kept so the html can be rebuilt in a new palette.
  inline constexpr const char* PLAIN_TIP_PROPERTY = "stencilPlainTip";

  // Empty for text that must be left as is: empty, or already rich text.
  QString enrichedToolTip(const QString& plain, const QFont* font = nullptr);
  // A tip whose text is data (a model's label, a file name): never read as html, even when it starts with '<'.
  void setPlainToolTip(QWidget* w, const QString& text);
  // The same for an action, whose tip a menu row or a tool button reads as html once it opens with a tag.
  void setPlainToolTip(QAction* a, const QString& text);

  // Composed control tooltips — browser utils.js composeControlTitle: heading, " (combo)"
  // and a "— reason" line while disabled, recomposed on every enabled/shortcut change.
  QString composeControlTitle(const QString& base, const QString& combo, bool disabled,
                              const QString& reason);
  inline constexpr const char* TIP_BASE_PROPERTY = "stencilTipBase";
  inline constexpr const char* TIP_REASON_PROPERTY = "stencilTipReason";
  inline constexpr const char* TIP_HOTKEY_PROPERTY = "stencilTipHotkey";
  // Unset, the base is read off the current tooltip (its trailing "(combo)" stripped).
  void setTipBase(QObject* target, const QString& base);
  void setTipReason(QObject* target, const QString& reason);
  // A widget with no shortcut of its own wears `hotkey`'s (browser data-hk-title).
  void setTipHotkey(QWidget* target, QAction* hotkey);
  void syncControlTip(QObject* target);

  Palette currentPalette();

  // One combo as keycap chips joined by "+". `scale` shrinks the caps for table and info rows; `lift` (px) raises
  // them over the words' middle, which Qt sets an inline image's centre on.
  QString comboKeycapsHtml(const QString& combo, const Palette& pal, bool mac = ON_MAC,
                           qreal scale = 1.0, int lift = 0);
  // The same caps and their "+" as ONE picture at `dpr` (Qt breaks a line before any inline image), and its size in px.
  std::pair<QImage, QSize> comboKeycapsImage(const QString& combo, const Palette& pal, bool mac, qreal scale, int lift, qreal dpr);
  // `img` as an inline picture of `logical` px whose middle rides the words' middle.
  QString inlineImgHtml(const QImage& img, const QSize& logical, const QString& alt, const char* cls = "");

}
