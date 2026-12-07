#include "ConsoleWindow.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/console/TypewriterReveal.hpp"

#include <QTextBlockFormat>
#include <QScrollBar>
#include <QTextEdit>
#include <QLabel>
#include <QTextCursor>

// The scrollback as it types in: the settled lines stay written, the unsettled tail is rewritten
// on every tick with each line's visible cut, coloured by its kind.

namespace stencil::gui {

  // window.css .console-out line-height 1.45, vice's boot screen its type's own (line-height: normal). A blank row is the
  // browser's: an empty .console-line has no height and the section under it a 4px margin.
  QTextBlockFormat ConsoleWindow::rowFormat(bool blank) const {
    QTextBlockFormat f;
    if (blank) f.setLineHeight(4, QTextBlockFormat::FixedHeight);
    else f.setLineHeight(support::skinTraits().hasConsoleBanner ? 100 : 145, QTextBlockFormat::ProportionalHeight);
    return f;
  }

  void ConsoleWindow::resetDocument() {
    output->clear();
    QTextCursor(output->document()).setBlockFormat(rowFormat(false));
    committed = 0;
    tailStart = 0;
  }

  void ConsoleWindow::repaintAll() {
    retintModalChrome(chrome, this);
    banner->setVisible(support::skinTraits().hasConsoleBanner);
    resetDocument();
    repaintTail();
  }

  void ConsoleWindow::repaintTail() {
    QTextCursor c(output->document());
    c.beginEditBlock();
    c.setPosition(tailStart);
    c.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
    c.removeSelectedText();
    // The cut merges the last settled row with the first one cut, which leaves it the cut row's format.
    if (committed > 0) c.setBlockFormat(rowFormat(reveal->at(committed - 1).text.isEmpty()));
    int settledEnd = tailStart;
    for (int i = committed; i < reveal->count(); ++i) {
      const support::TypewriterReveal::Line& line = reveal->at(i);
      if (i > 0) c.insertBlock(rowFormat(line.text.isEmpty()));
      QTextCharFormat fmt;
      const bool apart = line.head > 0 && (line.kind == support::ConsoleKind::ECHO || line.kind == support::ConsoleKind::ERROR);
      fmt.setForeground(apart ? inkFor(support::ConsoleKind::PLAIN) : inkFor(line.kind));
      if (line.kind == support::ConsoleKind::TITLE) fmt.setFontWeight(QFont::Bold);
      if (line.kind == support::ConsoleKind::TITLE) {
        fmt.setBackground(inkFor(line.kind));
        fmt.setForeground(palette().color(QPalette::Base));
      }
      const QString shown = reveal->visible(i);
      const int head = qMin(line.head, int(shown.size()));
      if (head > 0) {   // a help row's command or an echo's word in the accent; `error: ` bold red
        QTextCharFormat hf = fmt;
        hf.setForeground(inkFor(line.kind == support::ConsoleKind::ERROR ? support::ConsoleKind::ERROR : support::ConsoleKind::ECHO));
        if (line.kind == support::ConsoleKind::ERROR) hf.setFontWeight(QFont::Bold);
        if (line.kind == support::ConsoleKind::ERROR && support::skinTraits().hasReverseErrors) {
          hf.setForeground(hooks.screen ? hooks.screen() : QColor(Qt::black));
          hf.setBackground(inkFor(support::ConsoleKind::PLAIN));
        }
        c.insertText(shown.left(head), hf);
      }
      c.insertText(shown.mid(head), fmt);
      if (line.cut >= line.text.size()) {
        settledEnd = c.position();
        ++committed;
      } else {
        // The row typing now is the last drawn (view.js: a waiting row is empty, no height): blank rows under it
        // scrolled the view to their foot while the typing ran above, out of sight (user report).
        break;
      }
    }
    c.endEditBlock();
    tailStart = settledEnd;
    // The scrollbar's range lags the document layout; the cursor at the end is what scrolls reliably.
    QTextCursor end(output->document());
    end.movePosition(QTextCursor::End);
    output->setTextCursor(end);
    output->ensureCursorVisible();
    // A QTextEdit's frame margin lies under the last line: the cursor alone stops short of the foot.
    output->verticalScrollBar()->setValue(output->verticalScrollBar()->maximum());
  }

}  // namespace stencil::gui
