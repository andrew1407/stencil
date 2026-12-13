#pragma once

// Shared by the ChatDock*.cpp partials. Nested in `chatdock`: names like repolish and APPEAR_MS
// also live in other files' anonymous namespaces.

#include <QSize>
#include <QColor>
#include <QIcon>
#include <QImage>
#include <QList>
#include <QPair>
#include <QPixmap>
#include <QString>
#include <QStringList>
#include <functional>

class QObject;
class QToolButton;
class QWidget;
namespace stencil::gui { struct Palette; }

namespace stencil::gui::chatdock {

  inline constexpr int THUMB_EDGE = 160;
  // Browser .chat-result: a 44px cover thumbnail beside a label ellipsised at 120px.
  inline constexpr int RESULT_THUMB = 44;
  inline constexpr int RESULT_LABEL_MAX_PX = 120;
  // Its download / open buttons (browser .chat-hbtn.chat-result-btn): 28px, a 16px glyph.
  inline constexpr int RESULT_BUTTON = 28;
  inline constexpr int RESULT_ICON = 16;
  inline constexpr const char* RESULT_ICON_PROPERTY = "chatResultIcon";   // the glyph's iconSet name
  // A paired guest's name for the next user card, read and cleared by appendUser (contracts/pair §6c).
  inline constexpr const char* NEXT_BY_PROPERTY = "stencilChatNextBy";
  // On the dock while it sends words the user did not type for this turn (picked `ask` labels, a card resent,
  // a Retry of either): §10's echo guard reads no such turn (contracts/llm/llm-profiles.md).
  inline constexpr const char* NEXT_UNTYPED_PROPERTY = "stencilChatNextUntyped";
  // Runs `send` under that mark when `untyped`; the mark is gone once it returns.
  void sendMarked(QObject* dock, bool untyped, const std::function<void()>& send);
  inline constexpr int BUTTON_EDGE = 23;
  inline constexpr int HEADER_ICON = 13;
  // The context menu's assistant panel mirrors these exact numbers.
  inline constexpr int ACCENT_EDGE = 30;
  inline constexpr int ACCENT_ICON = 20;
  // browser css/animations/reveal/reveal.css chatCardLeave, enterLeave.js CHAT_LEAVE_MS
  inline constexpr int CHAT_LEAVE_MS = 260;
  inline constexpr int CHIP_NAME_MAX_PX = 150;
  // A removed chip HOLDS its slot so the scatter reads before the neighbours slide.
  inline constexpr int CHAT_CHIP_HOLD_MS = 140;
  // browser/extension controller.js MAX_ATTACHMENTS; past it the queue is refused (§7).
  inline constexpr int MAX_ATTACHMENTS = 3;
  // browser .chat-jump-btn / .chat-row-menu-btn rest opacity on all three surfaces
  inline constexpr double GHOST_REST_OPACITY = 0.7;
  // The transcript follows new content only inside this band.
  inline constexpr int STICKY_BOTTOM_PX = 40;

  inline constexpr int APPEAR_MS = 140;
  inline constexpr int APPEAR_SLIDE_PX = 6;
  // Default when torn off (browser chat/geometry.js FLOAT_DEFAULT 360×440), 5px wider so the per-row "…" clears
  // the transcript edge.
  inline constexpr QSize FLOATING_SIZE{365, 440};
  // The popover shape beside the toolbar icon (browser chat/geometry.js COMPACT_CHAT_W/H).
  inline constexpr QSize COMPACT_SIZE{340, 460};

  // The snapshot was taken already, so the bubble melts into its own dust rather than vanishing.
  void fadeOutAndDelete(QWidget* w);

  QToolButton* makeGhostButton(QWidget* parent, const QString& tooltip);
  // `icon` at `px`, every channel scaled by `gain`: Aqua's graphite art read as a smudge on its dark face.
  QIcon liftedIcon(const QIcon& icon, int px, double gain);

  // Qt matches selectors at polish time, not on every paint.
  void repolish(QWidget* w);

  // A chat splitter's pill, {at rest, lit}: vice's own inks, else the palette's border and accent.
  QPair<QColor, QColor> chatSplitterInk(const Palette& pal);

  // Decodes `paths` in order on the pool (EXIF-aware); `done` gets every one with its file name —
  // a null image where the decode failed — on the GUI thread, never once `ctx` is gone.
  using NamedImages = QList<QPair<QImage, QString>>;
  void readImageFilesThen(QObject* ctx, const QStringList& paths,
                          std::function<void(const NamedImages&)> done);
  // Queues the decoded ones of `read` in order while there is room (MAX_ATTACHMENTS); true when one
  // did not fit. `failed` collects the names of those that would not decode.
  bool queueAttachments(QList<QImage>& images, QStringList& names, const NamedImages& read,
                        QStringList* failed = nullptr);

  // Browser .chat-result-thumb: the picture cover-fills an `edge` square, rounded by `radius`,
  // inside a 1px border; `dpr` keeps it crisp on a Retina screen.
  QPixmap coverThumb(const QImage& image, int edge, int radius, const QColor& border, qreal dpr);

}  // namespace stencil::gui::chatdock
