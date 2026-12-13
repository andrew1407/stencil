// Return connects once, with or without a focus widget; a refusal clears the fields; the batch Disconnect forgets the selected servers, and a filter drops the rows it hides from the selection.
#include "connectRowParts.hpp"

namespace connectrow {

  void checkConnectGestures(quint16 port) {
  // Return in the URL field connects ONCE: a QLineEdit emits returnPressed and then lets the key reach
  // the dialog's DEFAULT button, so wiring both fired doConnect twice.
  {
    ConnectionManager fresh;
    ConnectDialog d(&fresh);
    d.resize(480, 420);
    d.show();
    pumpFor(50);
    QLineEdit* urlField = nullptr;
    for (QLineEdit* e : d.findChildren<QLineEdit*>())
      if (e->placeholderText() == QLatin1String("http://localhost:8090")) urlField = e;
    check(urlField != nullptr, "finds the URL field");
    if (urlField) {
      QStringList toasts;
      QObject::connect(&d, &ConnectDialog::toast, &d,
                       [&toasts](const QString& text, bool) { toasts << text; });
      urlField->setFocus();
      urlField->setText(QStringLiteral("http://127.0.0.1:%1").arg(port));
      QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
      QCoreApplication::sendEvent(urlField, &enter);
      pumpUntil([&fresh] { return !fresh.urls().isEmpty(); });
      pumpFor(80);   // …and let any second, spurious attempt land too
      check(fresh.urls().size() == 1, "Return added the connection");
      check(urlField->text().isEmpty(), "…and cleared the field it came from");
      check(!toasts.contains(QStringLiteral("Enter a server URL")),
            "…without complaining that the URL is missing over the connection it just made");
      check(toasts.isEmpty(), "one Return, one attempt, nothing to report");
      // The field's own filter is what carries it — not the default button, whose flag
      // Qt's autoDefault juggling takes away the moment another button here holds focus.
      check(fresh.urls().first().contains(QStringLiteral("127.0.0.1")),
            "…and it connected to what was typed");

      // …and the token field, which lost its own returnPressed with the URL field's:
      // the default button is what carries Return from anywhere in the dialog.
      QLineEdit* tokenField = nullptr;
      for (QLineEdit* e : d.findChildren<QLineEdit*>())
        if (e->placeholderText() == QLatin1String("(optional)")) tokenField = e;
      check(tokenField != nullptr, "finds the token field");
      if (tokenField) {
        urlField->setText(QStringLiteral("http://u2.example:%1").arg(port));
        tokenField->setFocus();
        QKeyEvent enter2(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
        QCoreApplication::sendEvent(tokenField, &enter2);
        pumpUntil([&fresh] { return fresh.urls().size() == 2; });
        pumpFor(80);
        check(fresh.urls().size() == 2, "Return from the token field connects as well");
        check(toasts.isEmpty(), "…and still has nothing to complain about");
      }
    }
  }

  // A refused credential clears the fields; an unreachable host does not. The refused one still leaves
  // a row (Status::EXPIRED, URL intact, Reconnect on it), so the fields that put it there are done.
  {
    ConnectionManager fresh;
    ConnectDialog d(&fresh);
    d.resize(480, 420);
    d.show();
    pumpFor(50);
    QLineEdit* urlField = nullptr;
    QLineEdit* tokenField = nullptr;
    for (QLineEdit* e : d.findChildren<QLineEdit*>()) {
      if (e->placeholderText() == QLatin1String("http://localhost:8090")) urlField = e;
      if (e->placeholderText() == QLatin1String("(optional)")) tokenField = e;
    }
    check(urlField != nullptr && tokenField != nullptr, "finds both fields");
    if (urlField && tokenField) {
      // Nothing is listening on this port, so the attempt leaves no client behind.
      QTcpServer probe;
      probe.listen(QHostAddress::LocalHost, 0);
      const quint16 dead = probe.serverPort();
      probe.close();
      urlField->setText(QStringLiteral("http://127.0.0.1:%1").arg(dead));
      tokenField->setText(QStringLiteral("tok"));
      QKeyEvent ret(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
      QCoreApplication::sendEvent(&d, &ret);
      pumpFor(400);
      const bool leftRow = fresh.find(QStringLiteral("http://127.0.0.1:%1").arg(dead)) != nullptr;
      check(!leftRow && !urlField->text().isEmpty(), "an unreachable host leaves no row and keeps the typed URL");
      // A refused credential (the mock answers refused.example with a 401) leaves an expired row: done with the fields.
      const QString refusedUrl = QStringLiteral("http://refused.example:%1").arg(port);
      urlField->setText(refusedUrl);
      tokenField->setText(QStringLiteral("bad"));
      QCoreApplication::sendEvent(&d, &ret);
      pumpUntil([&fresh, &refusedUrl] { return fresh.find(refusedUrl) != nullptr; });
      pumpFor(80);
      const auto* refused = fresh.find(refusedUrl);
      check(refused && refused->getStatus() == stencil::net::ServerClient::Status::EXPIRED,
            "the refused credential left a row, expired");
      check(urlField->text().isEmpty() && tokenField->text().isEmpty(), "…and cleared both fields");
      // …and one that connects clears both too.
      const QString okUrl = QStringLiteral("http://127.0.0.1:%1").arg(port);
      urlField->setText(okUrl);
      tokenField->setText(QStringLiteral("tok"));
      QCoreApplication::sendEvent(&d, &ret);
      pumpUntil([&fresh, &okUrl] { return fresh.find(okUrl) != nullptr; });
      check(fresh.find(okUrl) != nullptr, "the answering server is in the list");
      pumpFor(80);
      check(urlField->text().isEmpty(), "a server that is now in the list clears the URL field");
      check(tokenField->text().isEmpty(), "…and the token field");
    }
  }

  // Return connects even with NO focus widget: removing a row destroys the trash button that had the
  // focus, and a Return handler living on the fields never sees the key then.
  {
    ConnectionManager fresh;
    ConnectDialog d(&fresh);
    d.resize(480, 420);
    d.show();
    pumpFor(50);
    QLineEdit* urlField = nullptr;
    for (QLineEdit* e : d.findChildren<QLineEdit*>())
      if (e->placeholderText() == QLatin1String("http://localhost:8090")) urlField = e;
    check(urlField != nullptr, "finds the URL field");
    if (urlField) {
      urlField->setText(QStringLiteral("http://127.0.0.1:%1").arg(port));
      if (QWidget* f = QApplication::focusWidget()) f->clearFocus();
      check(QApplication::focusWidget() == nullptr, "…with the focus genuinely nowhere");
      QStringList toasts;
      QObject::connect(&d, &ConnectDialog::toast, &d,
                       [&toasts](const QString& text, bool) { toasts << text; });
      QKeyEvent ret(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
      QCoreApplication::sendEvent(&d, &ret);   // where the platform sends it with no focus
      pumpUntil([&fresh] { return !fresh.urls().isEmpty(); });
      pumpFor(60);
      check(fresh.urls().size() == 1, "Return still adds the connection");
      check(toasts.isEmpty(), "…once, with nothing to report");
    }
  }

  // The batch bar's Disconnect, confirmed, forgets exactly the selected servers and none other.
  {
    ConnectionManager fresh;
    QString err;
    const QStringList hosts{QStringLiteral("http://b1.example:%1").arg(port), QStringLiteral("http://b2.example:%1").arg(port),
                            QStringLiteral("http://b3.example:%1").arg(port)};
    for (const QString& u : hosts) stencil::test::connectNow(fresh, u, QString(), err);
    ConnectDialog d(&fresh);
    d.resize(480, 420);
    d.show();
    pumpFor(50);
    auto* list = d.findChild<QListWidget*>(QStringLiteral("connList"));
    const QList<QCheckBox*> boxes = list ? list->findChildren<QCheckBox*>(QStringLiteral("connRowSelect")) : QList<QCheckBox*>();
    check(fresh.urls().size() == 3 && boxes.size() == 3, "three servers, each row with its select box");
    if (boxes.size() == 3) {
      boxes[0]->setChecked(true);
      boxes[2]->setChecked(true);
      QPushButton* disc = nullptr;
      for (QPushButton* b : d.findChildren<QPushButton*>(QStringLiteral("dangerButton")))
        if (b->text() == QLatin1String("Disconnect") && b->isVisibleTo(&d)) disc = b;
      check(disc != nullptr, "two selected: the bar offers Disconnect");
      bool asked = false;
      QTimer watch;
      QObject::connect(&watch, &QTimer::timeout, [&] {
        auto* m = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (m && m->objectName() == QLatin1String("stencilConfirmModal")) { asked = true; m->accept(); }
      });
      watch.start(10);
      if (disc) disc->click();
      watch.stop();
      pumpUntil([&fresh] { return fresh.urls().size() == 1; });
      check(asked, "…which asks first");
      check(fresh.urls().size() == 1, "…and then forgets both selected servers");
      check(fresh.find(hosts[1]) != nullptr, "…keeping the one left unselected");
    }
  }

  // A filter that hides a selected row drops it from the selection (browser list.js): the batch bar
  // never acts on a server out of view, and the row comes back unticked.
  {
    ConnectionManager fresh;
    QString err;
    stencil::test::connectNow(fresh, QStringLiteral("http://f1.example:%1").arg(port), QString(), err);
    ConnectDialog d(&fresh);
    d.resize(480, 420);
    d.show();
    pumpFor(50);
    auto* list = d.findChild<QListWidget*>(QStringLiteral("connList"));
    auto* kind = d.findChild<QComboBox*>(QStringLiteral("connKindFilter"));
    QCheckBox* box = list ? list->findChild<QCheckBox*>(QStringLiteral("connRowSelect")) : nullptr;
    check(box && kind, "a row with its select box, and the filter");
    if (box && kind) {
      box->setChecked(true);
      kind->setCurrentIndex(kind->findData(QStringLiteral("admin")));   // a tokenless row holds no admin credential
      pumpFor(30);
      check(!box->isChecked(), "the hidden row is unticked");
      kind->setCurrentIndex(kind->findData(QStringLiteral("all")));
      pumpFor(30);
      QString count;
      for (QLabel* l : d.findChildren<QLabel*>())
        if (l->text().endsWith(QLatin1String(" selected"))) count = l->text();
      check(!box->isChecked() && count == QLatin1String("0 selected"),
            qPrintable(QStringLiteral("…and back on view it is still unselected, the bar counting none (%1)").arg(count)));
    }
  }

  }

}  // namespace connectrow
