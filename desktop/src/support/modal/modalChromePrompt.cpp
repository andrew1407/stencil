#include "modalChrome.hpp"
#include "modalChromeShared.hpp"
#include "../aqua/AquaCheckDelegate.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QEvent>
#include <QAbstractSpinBox>
#include <QAbstractItemView>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    // The words may name a project or a server: data, never markup.
    QLabel* plainLabel(const QString& text, QWidget* parent) {
      auto* l = new QLabel(text, parent);
      l->setTextFormat(Qt::PlainText);
      return l;
    }
    // The answer field: a text area sized in its own lines, or a single line (masked for a password).
    void addPromptField(QDialog& dlg, const PromptSpec& spec, QVBoxLayout* body, QLineEdit*& line, QPlainTextEdit*& area) {
      if (spec.multiline) {
        area = new QPlainTextEdit(spec.defaultValue, &dlg);
        area->setObjectName(QStringLiteral("modalPromptText"));
        area->setTabChangesFocus(true);   // Tab leaves the field; it never types a tab here
        // The field's OWN metrics: a fixed pixel height would drift with the platform font.
        const int pad = 16;
        area->setFixedHeight(area->fontMetrics().lineSpacing() * qMax(1, spec.rows) + pad);
        area->selectAll();
        body->addWidget(area);
      } else {
        line = new QLineEdit(spec.defaultValue, &dlg);
        line->setObjectName(QStringLiteral("modalPromptLine"));
        if (spec.password) line->setEchoMode(QLineEdit::Password);
        line->selectAll();
        body->addWidget(line);
      }
    }
    // The text AREA owns plain Enter, so only Ctrl/⌘+Enter saves from inside it; the buttons stay out of Qt's
    // default-button chain.
    void wirePromptKeys(QDialog& dlg, QLineEdit* line, QPushButton* okBtn, QPushButton* cancelBtn) {
      if (line) {
        okBtn->setDefault(true);
        okBtn->setAutoDefault(true);
        QObject::connect(line, &QLineEdit::returnPressed, &dlg, [&dlg, okBtn] {
          if (okBtn->isEnabled()) dlg.accept();
        });
      } else {
        cancelBtn->setAutoDefault(false);
        okBtn->setAutoDefault(false);
        auto* save = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), &dlg);
        QObject::connect(save, &QShortcut::activated, &dlg, &QDialog::accept);
        auto* saveEnter = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Enter), &dlg);
        QObject::connect(saveEnter, &QShortcut::activated, &dlg, &QDialog::accept);
      }
    }
  }  // namespace

  std::optional<QString> promptModal(QWidget* parent, const PromptSpec& spec) {
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("stencilPromptModal"));
    dlg.setWindowTitle(spec.title);
    ModalChrome chrome = installModalChrome(&dlg, spec.titleIcon, spec.title);
    auto* caption = plainLabel(spec.message, &dlg);
    caption->setWordWrap(true);
    chrome.body->addWidget(caption);

    QLineEdit* line = nullptr;
    QPlainTextEdit* area = nullptr;
    addPromptField(dlg, spec, chrome.body, line, area);
    auto* reason = plainLabel(QString(), &dlg);
    reason->setObjectName(QStringLiteral("modalPromptReason"));
    reason->setWordWrap(true);
    reason->hide();
    chrome.body->addWidget(reason);
    chrome.body->addStretch(1);

    QHBoxLayout* footer = addModalFooter(chrome);
    auto* cancelBtn = new QPushButton(spec.cancelLabel, &dlg);
    makeModalCta(cancelBtn, QStringLiteral("x"));
    footer->addWidget(cancelBtn);
    auto* okBtn = new QPushButton(spec.confirmLabel, &dlg);
    makeModalCta(okBtn, spec.confirmIcon);
    footer->addWidget(okBtn);
    QObject::connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    // The cursor follows, Qt having no `:disabled { cursor }` in QSS.
    const auto revalidate = [&spec, line, area, okBtn, reason] {
      if (!spec.validate) return;
      const QString text = (area ? area->toPlainText() : line->text()).trimmed();
      const QString why = spec.validate(text);
      const bool ok = why.isEmpty();
      okBtn->setEnabled(ok);
      okBtn->setCursor(ok ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
      okBtn->setToolTip(why);
      reason->setText(why);
      reason->setVisible(!ok);
    };
    if (line) QObject::connect(line, &QLineEdit::textChanged, &dlg, revalidate);
    else QObject::connect(area, &QPlainTextEdit::textChanged, &dlg, revalidate);
    revalidate();
    wirePromptKeys(dlg, line, okBtn, cancelBtn);
    dlg.setFixedWidth(MODAL_WIDTH);
    dlg.adjustSize();
    if (area) area->setFocus();
    else line->setFocus();
    armFlight(dlg, spec.flight);
    if (dlg.exec() != QDialog::Accepted) return std::nullopt;
    QString text = (area ? area->toPlainText() : line->text()).trimmed();
    if (spec.maxChars > 0) text = text.left(spec.maxChars);
    return text;
  }

  std::optional<QString> chooseModal(QWidget* parent, const ChooseSpec& spec) {
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("stencilChooseModal"));
    dlg.setWindowTitle(spec.title);
    ModalChrome chrome = installModalChrome(&dlg, spec.titleIcon, spec.title);
    auto* msg = plainLabel(spec.message, &dlg);
    msg->setWordWrap(true);
    msg->setTextInteractionFlags(Qt::NoTextInteraction);
    chrome.body->addWidget(msg);
    // Browser .confirm-choose-row.
    auto* select = new QComboBox(&dlg);
    select->setObjectName(QStringLiteral("modalChooseSelect"));
    select->setCursor(Qt::PointingHandCursor);
    select->view()->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);   // a long list ends on its last row
    for (const ChooseOption& o : spec.options)
      select->addItem(o.label.isEmpty() ? o.value : o.label, o.value);
    if (spec.currentIndex >= 0 && spec.currentIndex < select->count())
      select->setCurrentIndex(spec.currentIndex);
    support::wearAquaCheck(select);   // a modal: the skin cannot change while it is open
    chrome.body->addSpacing(2);   // + the body's own 10px gap = the browser's 12px
    chrome.body->addWidget(select);
    chrome.body->addStretch(1);

    QHBoxLayout* footer = addModalFooter(chrome);
    auto* cancelBtn = new QPushButton(spec.cancelLabel, &dlg);
    makeModalCta(cancelBtn, QStringLiteral("x"));
    cancelBtn->setAutoDefault(false);
    footer->addWidget(cancelBtn);
    auto* okBtn = new QPushButton(spec.confirmLabel, &dlg);
    makeModalCta(okBtn, spec.confirmIcon);
    okBtn->setDefault(true);   // Enter confirms, Escape rejects (QDialog)
    okBtn->setAutoDefault(true);
    footer->addWidget(okBtn);
    QObject::connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.setFixedWidth(MODAL_WIDTH);
    dlg.adjustSize();
    select->setFocus();   // the browser focuses its select
    armFlight(dlg, spec.flight);
    if (dlg.exec() != QDialog::Accepted || select->count() == 0) return std::nullopt;
    return select->currentData().toString();
  }

  QString showSaveDialog(QWidget* parent, const QString& title,
                         const QString& suggested, const QString& filter) {
    QFileDialog dlg(parent, title, suggested, filter);
    dlg.setAcceptMode(QFileDialog::AcceptSave);
    dlg.setFileMode(QFileDialog::AnyFile);
    if (dlg.exec() != QDialog::Accepted || dlg.selectedFiles().isEmpty()) return QString();
    return dlg.selectedFiles().first();
  }

  bool confirmYesNo(QWidget* parent, const QString& title, const QString& text) {
    // The browser's styled confirm (modalChrome confirmModal), never a native QMessageBox.
    ConfirmSpec spec;
    spec.title = title;
    spec.message = text;
    return confirmModal(parent, spec);
  }

  namespace {
    // The stylesheet's polish of a spin box's editor zeroes its text margins (user report: the text sat on the
    // border), so the inset goes back on every polish, restyle and show.
    class SpinInset : public QObject {
     public:
      using QObject::QObject;
      bool eventFilter(QObject* o, QEvent* e) override {
        const QEvent::Type t = e->type();
        if (t != QEvent::Polish && t != QEvent::StyleChange && t != QEvent::Show) return false;
        const int inset = support::skinTraits().fieldTextMarginPx;
        if (auto* edit = qobject_cast<QLineEdit*>(o); edit && edit->textMargins().left() != inset) edit->setTextMargins(inset, 0, 0, 0);
        return false;
      }
    };
    // A number field steps on the wheel only once it has focus, as the browser's do: scrolling a window over one
    // walked it 50 ms a notch (a hold-to-draw delay found at 1450 ms; user report). The wheel goes on to the scroller.
    class WheelWhenFocused : public QObject {
     public:
      using QObject::QObject;
      bool eventFilter(QObject* o, QEvent* e) override {
        auto* spin = qobject_cast<QAbstractSpinBox*>(o);
        if (e->type() != QEvent::Wheel || !spin || spin->hasFocus() || !spin->parentWidget()) return false;
        QCoreApplication::sendEvent(spin->parentWidget(), e);
        return true;
      }
    };
  }  // namespace

  void insetModalSpinText(QWidget* root) {
    if (!root) return;
    for (QAbstractSpinBox* spin : root->findChildren<QAbstractSpinBox*>()) {
      if (!spin->property("wheelWhenFocused").toBool()) {
        spin->setProperty("wheelWhenFocused", true);
        spin->setFocusPolicy(Qt::StrongFocus);
        spin->installEventFilter(new WheelWhenFocused(spin));
      }
      if (auto* edit = spin->findChild<QLineEdit*>(QString(), Qt::FindDirectChildrenOnly)) {
        edit->setTextMargins(support::skinTraits().fieldTextMarginPx, 0, 0, 0);
        if (edit->property("spinInset").toBool()) continue;   // one keeper per editor
        edit->setProperty("spinInset", true);
        edit->installEventFilter(new SpinInset(edit));
      }
    }
  }
}  // namespace stencil::gui

