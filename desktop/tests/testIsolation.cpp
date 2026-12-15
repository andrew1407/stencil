// Linked into every test binary: a default QSettings lands as INI under the test's own
// STENCIL_STATE_DIR, and QDir::tempPath() (ctest's per-test TMPDIR) exists, so no run writes the
// user's preferences or shared temp dir, or hands what it wrote to the next run or a sibling suite.
#include <QCoreApplication>
#include <QDir>
#include <QSettings>

namespace {
  // Before main: a suite may take a QTemporaryDir before its QApplication exists.
  [[maybe_unused]] const bool tempMade = QDir().mkpath(QDir::tempPath());

  void isolateTest() {
    const QString state = qEnvironmentVariable("STENCIL_STATE_DIR");
    if (state.isEmpty()) return;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, QDir(state).filePath(QStringLiteral("qsettings")));
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, QDir(state).filePath(QStringLiteral("qsettings-system")));
  }
}  // namespace

Q_COREAPP_STARTUP_FUNCTION(isolateTest)
