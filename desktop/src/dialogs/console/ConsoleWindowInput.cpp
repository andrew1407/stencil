#include "ConsoleWindow.hpp"
#include "consoleGrammar.hpp"
#include "skinPrefs.hpp"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPointer>
#include <QLineEdit>

// The prompt's keys: Enter runs, Tab cycles the completions, Up/Down walk the history.

namespace stencil::gui {

  void ConsoleWindow::submit(const QString& typed) {
    line.setText(typed);
    const QString text = line.take(support::consoleHistoryText);
    prompt->clear();
    if (text.isEmpty()) return;
    // The echo as the Zig console prints it: the prompt and a known command's word in the accent, a typed key masked.
    const support::ParsedConsoleLine parsed = support::parseConsoleLine(text);
    const QString shown = support::consoleEchoText(text);
    const int wordEnd = shown.indexOf(QLatin1Char(' ')) < 0 ? shown.size() : shown.indexOf(QLatin1Char(' '));
    const int head = support::resolveConsoleCommand(parsed.word, false) ? 2 + wordEnd : 2;
    print({{QStringLiteral("> ") + shown, support::ConsoleKind::ECHO, head}});
    if (!hooks.run) return;
    hooks.run(text, [guard = QPointer<ConsoleWindow>(this)](const support::ConsoleOutput& out) {
      if (!guard) return;
      if (!out.lines.isEmpty()) guard->print(out.lines);
      guard->applyEffect(out.effect);
    });
  }

  // Every skin's prompt keeps a block caret (browser blockCaret.js): one solid cell at the insertion point, never
  // cut at the field's left edge, the letter under it (an empty field's, the hint's first) reprinted in the ground.
  void ConsoleWindow::paintBlockCaret(QPaintEvent* e) {
    paintingPrompt = true;
    QCoreApplication::sendEvent(prompt, e);
    paintingPrompt = false;
    if (!prompt->hasFocus()) return;
    const QFontMetrics fm(prompt->font());
    const QString text = prompt->text().isEmpty() ? prompt->placeholderText() : prompt->text();
    const int at = prompt->text().isEmpty() ? 0 : prompt->cursorPosition();
    const QChar under = at < text.size() ? text.at(at) : QLatin1Char(' ');
    const QRect caret = prompt->inputMethodQuery(Qt::ImCursorRectangle).toRect();
    const int width = fm.horizontalAdvance(under == QLatin1Char(' ') ? QLatin1Char('0') : under);
    const QRect cell(qMax(0, caret.center().x()), caret.top(), width, caret.height());   // the rect is a span centred on the caret
    QPainter p(prompt);
    p.fillRect(cell, hooks.ink ? hooks.ink() : Qt::white);
    if (under == QLatin1Char(' ')) return;
    p.setFont(prompt->font());
    p.setPen(hooks.screen ? hooks.screen() : Qt::black);
    p.drawText(QPoint(cell.left(), cell.top() + (cell.height() - fm.height()) / 2 + fm.ascent()), QString(under));
  }

  bool ConsoleWindow::eventFilter(QObject* o, QEvent* e) {
    if (o == prompt && e->type() == QEvent::Paint && !paintingPrompt && support::skin() != support::Skin::DEFAULT) {
      paintBlockCaret(static_cast<QPaintEvent*>(e));
      return true;
    }
    if (o != prompt || e->type() != QEvent::KeyPress) return QDialog::eventFilter(o, e);
    auto* k = static_cast<QKeyEvent*>(e);
    switch (k->key()) {
      case Qt::Key_Return:
      case Qt::Key_Enter:
        submit(prompt->text());
        return true;
      case Qt::Key_Tab:
        if (!hooks.completions) return true;
        if (line.text().trimmed() != prompt->text().trimmed()) line.setText(prompt->text().trimmed());
        line.completeWith(hooks.completions, [this](const QStringList& names) {
          QStringList slashed;
          for (const QString& n : names) slashed << QLatin1Char('/') + n;
          print({{slashed.join(QStringLiteral("  ")), support::ConsoleKind::PLAIN}});
        });
        prompt->setText(line.text());
        return true;
      case Qt::Key_Up:
        line.historyUp();
        prompt->setText(line.text());
        return true;
      case Qt::Key_Down:
        line.historyDown();
        prompt->setText(line.text());
        return true;
      default:
        return QDialog::eventFilter(o, e);
    }
  }

}  // namespace stencil::gui
