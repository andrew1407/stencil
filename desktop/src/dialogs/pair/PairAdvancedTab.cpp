#include "PairAdvancedTab.hpp"
#include "PairDialog.hpp"
#include "tipContent.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    QLabel* hint(const QString& text, QWidget* parent) {
      auto* l = new QLabel(text, parent);
      l->setObjectName(QStringLiteral("pairHint"));
      l->setWordWrap(true);
      return l;
    }
  }  // namespace

  PairAdvancedTab::PairAdvancedTab(Hooks hooks, Say say, QWidget* parent)
      : QWidget(parent), h(std::move(hooks)), say(std::move(say)) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 14, 0, 0);   // browser .oi-tabs margin-bottom, as the other pages
    v->setSpacing(BODY_SPACING);
    stunField = field("pairStun", QStringLiteral("stun:stun.example.org:3478"), tr("STUN address"));
    stunField->setText(h.stun ? h.stun() : QString());
    connect(stunField, &QLineEdit::editingFinished, this, &PairAdvancedTab::commitStun);
    v->addWidget(modalRow(this, tr("STUN address"), stunField, true));
    v->addWidget(hint(tr("Empty: the same machine and the same network only. A STUN address lets "
                         "two networks meet; it learns both addresses."), this));
    v->addWidget(buildTurnHead());
    turnField = field("pairTurn", QStringLiteral("turn:turn.example.org:3478"), tr("TURN address"));
    v->addWidget(modalRow(this, tr("TURN address"), turnField, true));
    userField = field("pairTurnUser", tr("Username"), tr("TURN username"));
    passField = field("pairTurnPass", tr("Password"), tr("TURN password"));
    passField->setEchoMode(QLineEdit::Password);
    auto* login = new QHBoxLayout;
    login->setContentsMargins(0, 0, 0, 0);
    login->setSpacing(8);
    login->addWidget(userField, 1);
    login->addWidget(passField, 1);
    v->addWidget(modalRow(this, tr("Login"), login));
    for (QLineEdit* f : {turnField, userField, passField})
      connect(f, &QLineEdit::editingFinished, this, &PairAdvancedTab::commitTurn);
    v->addWidget(hint(tr("Only when nothing direct gets through: a relay you run or rent carries the pairing, "
                         "still encrypted end to end. Held for this session only; never saved, never sent to "
                         "the other side."), this));
    sync();
  }

  QLineEdit* PairAdvancedTab::field(const char* objectName, const QString& placeholder, const QString& name) {
    auto* f = new QLineEdit(this);
    f->setObjectName(QLatin1String(objectName));
    f->setPlaceholderText(placeholder);
    f->setAccessibleName(name);
    return f;
  }

  QWidget* PairAdvancedTab::buildTurnHead() {
    auto* head = new QWidget(this);
    auto* row = new QHBoxLayout(head);
    row->setContentsMargins(0, 6, 0, 0);
    row->addWidget(modalSectionLabel(tr("TURN relay"), head), 1, Qt::AlignVCenter);
    forgetBtn = new QPushButton(tr("Forget"), head);
    forgetBtn->setObjectName(QStringLiteral("pairTurnForget"));
    makeModalCta(forgetBtn, QStringLiteral("trash"));
    forgetBtn->setAutoDefault(false);   // Return in a login field commits it, never forgets it
    setTipBase(forgetBtn, tr("Forget the relay's login now"));
    connect(forgetBtn, &QPushButton::clicked, this, [this] {
      if (h.forgetTurn) h.forgetTurn();
      sync();
      say(QString(), false);
    });
    row->addWidget(forgetBtn, 0, Qt::AlignVCenter);
    return head;
  }

  // The labels share the widest one's column; their font is the skin's, known once polished.
  void PairAdvancedTab::showEvent(QShowEvent* event) {
    QList<QLabel*> labels;
    for (QLabel* l : findChildren<QLabel*>())
      if (l->property("vsLabel").toBool()) labels << l;
    int widest = 0;
    for (QLabel* l : labels) widest = std::max(widest, l->sizeHint().width());
    for (QLabel* l : labels) l->setMinimumWidth(widest);
    QWidget::showEvent(event);
  }

  void PairAdvancedTab::commitStun() {
    const QString v = stunField->text().trimmed();
    if (!v.isEmpty() && !pair::isStunAddress(v)) {
      say(tr("Not a STUN address; write it as stun:host or stun:host:port"), true);
      stunField->setText(h.stun ? h.stun() : QString());
      return;
    }
    if (h.setStun) h.setStun(v);
    say(QString(), false);
  }

  // Held once all three are there; a held password stays when its field is left empty.
  void PairAdvancedTab::commitTurn() {
    const pair::TurnServer was = h.turn ? h.turn() : pair::TurnServer();
    const QString url = turnField->text().trimmed();
    if (!url.isEmpty() && !pair::isTurnAddress(url)) {
      say(tr("Not a TURN address; write it as turn:host or turn:host:port"), true);
      turnField->setText(was.url);
      return;
    }
    const pair::TurnServer next{url, userField->text().trimmed(),
                                passField->text().isEmpty() ? was.password : passField->text()};
    if (next.isSet() && h.holdTurn) h.holdTurn(next);
    say(QString(), false);
    if (h.turn && h.turn().isSet()) sync();
  }

  void PairAdvancedTab::sync() {
    const pair::TurnServer t = h.turn ? h.turn() : pair::TurnServer();
    turnField->setText(t.url);
    userField->setText(t.username);
    passField->clear();
    passField->setPlaceholderText(t.isSet() ? tr("Held for this session") : tr("Password"));
    PairDialog::gate(forgetBtn, t.isSet(), tr("No relay login is held"));
    shownHeld = t.isSet();
  }

  void PairAdvancedTab::refresh() {
    if ((h.turn && h.turn().isSet()) != shownHeld) sync();
  }

}  // namespace stencil::gui
