#pragma once
// Shared ground for the skin and logo GUI suites (tests/app/logo/, the theme lens): the shown
// window, its logo stage and hold, a typed word, the stored settings' bytes, and a skin's
// recorded projects forgotten before a case paints its own.
#include "MainWindow.gui.hpp"
#include "LogoStage.hpp"

#include <QFile>
#include <QMouseEvent>
#include <vector>

namespace stencil::guitest {
  inline bool shown(MainWindow& win) {
    win.resize(1000, 760);
    win.show();
    return QTest::qWaitForWindowExposed(&win);
  }

  inline stencil::gui::LogoStage* stageOf(MainWindow& win) {
    return win.findChild<stencil::gui::LogoStage*>("logoStage");
  }

  // Press the logo and cut its hold short, as a held press would open the stage.
  inline void holdLogo(MainWindow& win, QToolButton* logo) {
    auto* hold = stageOf(win)->findChild<QTimer*>("logoHold");
    const QPoint c = logo->rect().center();
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(c), logo->mapToGlobal(c), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(logo, &press);
    QVERIFY(hold->isActive());
    hold->setInterval(1);
    QTest::qWait(60);
  }

  inline QByteArray settingsBytes() {
    QFile f(stencil::gui::fileStore::settingsPath());
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  }

  // Typed where the keyboard is, else into the window.
  inline void type(MainWindow& win, const QString& word) {
    QWidget* to = QApplication::focusWidget() ? QApplication::focusWidget() : &win;
    QTest::keyClicks(to, word);
  }

  // A skin's word typed into the window and its dressing given time to land; "" keeps the plain look.
  inline void dress(MainWindow& win, const char* word) {
    if (!*word) return;
    const stencil::support::Skin before = stencil::support::skin();
    type(win, QString::fromLatin1(word));
    QVERIFY2(QTest::qWaitFor([before] { return stencil::support::skin() != before; }, 3000), word);
    QTest::qWait(30);   // the restyle's queued polish lands
  }

  // Kept in STENCIL_COMPARE_DIR, when set, for a side-by-side look at the browser's.
  inline void keepForCompare(const QImage& img, const QString& name) {
    if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR")) img.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + '/' + name);
  }

  // Drops every stored project named `name` (any case, trimmed) with its picture.
  inline void forgetProjectsNamed(const QString& name) {
    std::vector<stencil::gui::Project> kept;
    for (const stencil::gui::Project& p : stencil::gui::fileStore::loadProjects()) {
      if (QString::fromStdString(p.meta.name).trimmed().toLower() != name) kept.push_back(p);
      else QFile::remove(p.imagePath);
    }
    stencil::gui::fileStore::saveProjects(kept);
  }
}  // namespace stencil::guitest
