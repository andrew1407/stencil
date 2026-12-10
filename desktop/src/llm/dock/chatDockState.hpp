#pragma once
// The ChatDock's own furniture, grouped as plain value-type bags the dock holds by value — the
// same shape MainWindow uses for pop/fs/units. Keeps the moc'd ChatDock.hpp to its interface.
#include <QImage>
#include <QLayout>
#include <QList>
#include <QMargins>
#include <QString>
#include <QStringList>

class QLabel;
class QProgressBar;
class QToolButton;
class QVariantAnimation;
class QVBoxLayout;
class QWidget;

namespace stencil::gui {

  class PillSplitter;

  struct ChatTranscriptParts {
    PillSplitter* splitter = nullptr;
    QToolButton* jumpTop = nullptr;
    QToolButton* jumpBottom = nullptr;
    QWidget* transcript = nullptr;
    QVBoxLayout* transcriptLayout = nullptr;
    QWidget* inputArea = nullptr;
  };

  struct ChatTitleBarParts {
    QWidget* titleBar = nullptr;
    QLabel* headerIcon = nullptr;
    QLabel* headerTitle = nullptr;
    QToolButton* clearBtn = nullptr;
    QToolButton* floatBtn = nullptr;
    QToolButton* closeBtn = nullptr;
    QList<QToolButton*> dockBtns;
  };
  // Aqua: the close light and the dock lights lead, the title trails (browser css/aqua/windows.css);
  // otherwise the title leads (ChatDockChrome.cpp).
  // `pad` is the row's plain padding: a skin's frames add their inset over whatever its owner sets (vice).
  void arrangeChatTitleBar(const ChatTitleBarParts& parts, bool aqua, const QMargins& pad);
  // The header's order and padding and the transcript's padding, as the current skin's browser panel has them.
  void fitChatToSkin(const ChatTitleBarParts& parts, QLayout* transcript);

  struct ChatComposerParts {
    QWidget* dropCue = nullptr;
    QLabel* dropCueIcon = nullptr;
    QLabel* dropCueText = nullptr;
    QVariantAnimation* dropCueAnim = nullptr;
    QWidget* suggest = nullptr;
    QToolButton* send = nullptr;
    QToolButton* attach = nullptr;
    QToolButton* gear = nullptr;
    QToolButton* more = nullptr;
    QLabel* statusDot = nullptr;
    QWidget* attachTray = nullptr;
    QProgressBar* busy = nullptr;
    bool busyFlag = false;
    QList<QImage> images;
    QStringList imageNames;
    QString videoPath;
  };

}  // namespace stencil::gui
