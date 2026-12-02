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

  // Retrowave's prompt keeps a block caret (browser windows.css caret-shape: block): one cell over the prompt's own
  // paint in difference, so the letter under it shows through inverted.
  void ConsoleWindow::paintBlockCaret(QPaintEvent* e) {
    paintingPrompt = true;
    QCoreApplication::sendEvent(prompt, e);
    paintingPrompt = false;
    if (!prompt->hasFocus() || prompt->text().isEmpty()) return;   // empty, the bar: the browser's block is a half-moon there
    const QFontMetrics fm(prompt->font());
    const QString text = prompt->text();
    const int at = prompt->cursorPosition();
    const QChar under = at < text.size() ? text.at(at) : QLatin1Char(' ');
    const QRect caret = prompt->inputMethodQuery(Qt::ImCursorRectangle).toRect();
    QPainter p(prompt);
    p.setCompositionMode(QPainter::CompositionMode_Difference);
    p.fillRect(QRect(caret.center().x(), caret.top(), fm.horizontalAdvance(under), caret.height()), hooks.ink ? hooks.ink() : Qt::white);
  }

  bool ConsoleWindow::eventFilter(QObject* o, QEvent* e) {
    if (o == prompt && e->type() == QEvent::Paint && !paintingPrompt && support::isRetrowave()) {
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
