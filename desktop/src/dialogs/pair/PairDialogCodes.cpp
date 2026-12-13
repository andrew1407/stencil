// The Pairing window's code fields: one to paste a code into, by hand or from the clipboard, and one that
// shows a code to copy back as a display, never an input, selected only by the user (user report).
// Browser twins: ui/pair/joinTab.js, copyText.js.
#include "PairConfig.hpp"
#include "PairDialog.hpp"

#include <QApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QLineEdit>
#include <QRegularExpression>

namespace stencil::gui {

  namespace {
    // The field holds 1/16 over the code cap, the whitespace a wrapped paste carries: the decoder refuses a
    // code that is too long (PairCodes `tooLong`), where a field at the cap cut it to fit and it failed as garbled.
    constexpr int WRAP_SLACK = 16;
  }  // namespace

  QLineEdit* PairDialog::codeField(QWidget* parent, const QString& objectName, const QString& placeholder) {
    auto* f = new QLineEdit(parent);
    f->setObjectName(objectName);
    f->setPlaceholderText(placeholder);
    const int cap = stencil::net::pair::config().code.value(QLatin1String("maxCodeChars")).toInt(32767);
    f->setMaxLength(cap + cap / WRAP_SLACK + 1);
    return f;
  }

  // Its textChanged gates the button beside it; an empty clipboard says so on the window's line.
  void PairDialog::pasteInto(QLineEdit* field) {
    static const QRegularExpression space(QStringLiteral("\\s+"));
    const QString text = QGuiApplication::clipboard()->text().remove(space);   // as the decoder reads it: no whitespace counts
    field->setFocus();
    if (text.isEmpty()) return say(tr("The clipboard holds no text — copy the code first"), true);
    say(QString());
    field->setText(text);
    field->setCursorPosition(0);
  }

  void PairDialog::copyText(const QString& text, const QString& what) {
    if (text.isEmpty()) return;
    QApplication::clipboard()->setText(text);
    emit copied(what);
  }

  QLineEdit* PairDialog::codeDisplay(QWidget* parent, const QString& objectName) {
    QLineEdit* f = codeField(parent, objectName, QString());
    f->setReadOnly(true);
    f->setProperty(CODE_DISPLAY_PROPERTY, true);
    return f;
  }

}  // namespace stencil::gui
