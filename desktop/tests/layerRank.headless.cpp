// The layer ranks of desktop/src (ARCHITECTURE.md: model → net/, io/ → support/ → canvas/, dialogs/,
// llm/ → app/): no file includes a header of a higher layer outside a frozen allowance that only shrinks.
// Three ratchets ride along: MainWindow.hpp's friend list, primaryScreen() only as a fallback, and which skin
// is on asked only inside the skin folders — elsewhere a call site asks SkinTraits or SkinLookStrategy.
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <cstdio>
#include <iterator>

#include "support/check.hpp"

namespace {

  QDir repoRoot() {
    QDir d(QCoreApplication::applicationDirPath());
    while (!d.exists(QStringLiteral("CLAUDE.md")) && d.cdUp()) {}
    return d;
  }

  const QHash<QString, int> RANK = {{"model", 0}, {"net", 2}, {"io", 2}, {"support", 3},
                                    {"canvas", 4}, {"dialogs", 4}, {"llm", 4}, {"app", 5}};

  // "file → header" includes that still reach up a layer. Shrink this list; never add to it.
  const char* RANK_ALLOWANCE[] = {
      "io/fileStore.hpp → llmSettings.hpp",
      "io/fileStore.hpp → accentDefaults.hpp",
      "io/fileStore.hpp → defaultVisuals.hpp",
      "io/fileStoreSession.cpp → accentDefaults.hpp",
  };

  // MainWindow's friends: the parts not yet owned objects behind a Hooks seam. Shrink; never add.
  const char* FRIENDS[] = {
      "WindowEvents", "WindowAssembly", "::MainWindowGuiTest",
  };

  // Files that ask the primary screen for itself, no other screen in reach. Shrink; never add.
  const char* PRIMARY_SCREEN_ALLOWANCE[] = {
      "llm/panel/chatMenuPanelParts.hpp",
      "support/tip/tipContentKeys.cpp",
  };

  // isWebcore() … isFeelStencil() calls outside support/{skin,webcore,aqua,retrowave,vice,destiny,creed,playstencil,feelstencil}/
  // and skinPrefs.hpp, which defines them: per file, at most this many — none; a decision is a trait or a look's method.
  const QHash<QString, int> SKIN_CALL_ALLOWANCE = {};

  QSet<QString> setOf(const char* const* from, int n) {
    QSet<QString> out;
    for (int i = 0; i < n; ++i) out.insert(QString::fromUtf8(from[i]));
    return out;
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  const QDir src(repoRoot().filePath(QStringLiteral("desktop/src")));
  check(src.exists(), "desktop/src found");

  QHash<QString, QString> owner;   // header basename → its group
  QDirIterator hi(src.absolutePath(), {QStringLiteral("*.hpp"), QStringLiteral("*.h")}, QDir::Files,
                  QDirIterator::Subdirectories);
  while (hi.hasNext()) {
    const QFileInfo fi(hi.next());
    if (!owner.contains(fi.fileName())) owner.insert(fi.fileName(), src.relativeFilePath(fi.absoluteFilePath()).section('/', 0, 0));
  }

  QStringList unranked;   // a folder missing from RANK would be exempt from every rule below
  for (const QString& g : src.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    if (!RANK.contains(g)) unranked << g;
  check(unranked.isEmpty(), qPrintable("every folder under desktop/src has a rank " + unranked.join(QLatin1Char(' '))));
  // app/ is the top of the order, so the upward rule below is also "nothing below app/ includes an app/ header".
  bool appOnTop = true;
  for (auto r = RANK.cbegin(); r != RANK.cend(); ++r) appOnTop &= r.key() == QStringLiteral("app") || r.value() < RANK.value(QStringLiteral("app"));
  check(appOnTop, "app/ ranks above every other folder");

  const QSet<QString> rankAllowed = setOf(RANK_ALLOWANCE, int(std::size(RANK_ALLOWANCE)));
  const QSet<QString> screenAllowed = setOf(PRIMARY_SCREEN_ALLOWANCE, int(std::size(PRIMARY_SCREEN_ALLOWANCE)));
  static const QRegularExpression INCLUDE(QStringLiteral("^\\s*#\\s*include\\s+\"([^\"]+)\""));
  // A fallback: the else of a ternary on a screen, or `if (!s) s = …primaryScreen()`.
  static const QRegularExpression FALLBACK(QStringLiteral("(\\?[^;]*:\\s*|^\\s*:\\s*|if \\(!\\w+\\)\\s*\\w+\\s*=\\s*)Q\\w*::primaryScreen\\(\\)"));
  static const QRegularExpression SKIN_CALL(QStringLiteral("\\bis(Webcore|Aqua|Retrowave|Vice|Destiny|Creed|PlayStencil|FeelStencil)\\(\\)"));
  static const QRegularExpression SKIN_HOME(QStringLiteral("^support/(skin|webcore|aqua|retrowave|vice|destiny|creed|playstencil|feelstencil)/|^support/skinPrefs\\.hpp$"));
  QHash<QString, int> skinCalls;
  QStringList upward, bareScreen;
  QSet<QString> sawRank, sawScreen;
  QDirIterator it(src.absolutePath(), {QStringLiteral("*.cpp"), QStringLiteral("*.hpp"), QStringLiteral("*.mm")},
                  QDir::Files, QDirIterator::Subdirectories);
  int scanned = 0;
  while (it.hasNext()) {
    const QString path = it.next();
    const QString rel = src.relativeFilePath(path);
    const QString group = rel.section('/', 0, 0);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) continue;
    ++scanned;
    for (const QByteArray& raw : f.readAll().split('\n')) {
      const QString line = QString::fromUtf8(raw);
      if (!SKIN_HOME.match(rel).hasMatch())
        for (auto sk = SKIN_CALL.globalMatch(line); sk.hasNext(); sk.next()) ++skinCalls[rel];
      if (line.contains(QLatin1String("primaryScreen()")) && !FALLBACK.match(line).hasMatch()) {
        sawScreen.insert(rel);
        if (!screenAllowed.contains(rel)) bareScreen << rel + ": " + line.trimmed();
      }
      const auto m = INCLUDE.match(line);
      if (!m.hasMatch()) continue;
      const QString inc = QFileInfo(m.captured(1)).fileName();
      const QString to = owner.value(inc);
      if (to.isEmpty() || to == group || !RANK.contains(group) || RANK.value(to) <= RANK.value(group)) continue;
      const QString pair = rel + " → " + inc;
      sawRank.insert(pair);
      if (!rankAllowed.contains(pair)) upward << pair + " (" + group + " below " + to + ")";
    }
  }
  check(scanned > 150, "the whole desktop/src tree was read");

  for (const QString& v : upward) std::printf("  upward include: %s\n", qPrintable(v));
  check(upward.isEmpty(), "no file includes a header of a higher layer");
  for (const QString& a : rankAllowed)
    if (!sawRank.contains(a)) std::printf("  stale rank allowance: %s\n", qPrintable(a));
  check(QSet<QString>(rankAllowed).subtract(sawRank).isEmpty(), "every rank allowance is still needed");

  for (const QString& v : bareScreen) std::printf("  primaryScreen() with no screen before it: %s\n", qPrintable(v));
  check(bareScreen.isEmpty(), "primaryScreen() is only ever the fallback");
  check(QSet<QString>(screenAllowed).subtract(sawScreen).isEmpty(), "every primaryScreen allowance is still needed");

  for (auto it = skinCalls.cbegin(); it != skinCalls.cend(); ++it)
    if (it.value() > SKIN_CALL_ALLOWANCE.value(it.key()))
      std::printf("  asks which skin is on: %s (%d, allowed %d)\n", qPrintable(it.key()), it.value(), SKIN_CALL_ALLOWANCE.value(it.key()));
  for (auto it = SKIN_CALL_ALLOWANCE.cbegin(); it != SKIN_CALL_ALLOWANCE.cend(); ++it)
    if (skinCalls.value(it.key()) < it.value())
      std::printf("  skin-call allowance to lower: %s (%d now, allowed %d)\n", qPrintable(it.key()), skinCalls.value(it.key()), it.value());
  bool skinOk = true;
  for (auto it = skinCalls.cbegin(); it != skinCalls.cend(); ++it) skinOk &= it.value() <= SKIN_CALL_ALLOWANCE.value(it.key());
  check(skinOk, "no file asks which skin is on beyond its allowance");
  bool skinTight = true;
  for (auto it = SKIN_CALL_ALLOWANCE.cbegin(); it != SKIN_CALL_ALLOWANCE.cend(); ++it) skinTight &= skinCalls.value(it.key()) == it.value();
  check(skinTight, "every skin-call allowance is exactly what is left");

  QFile mw(src.filePath(QStringLiteral("app/MainWindow.hpp")));
  check(mw.open(QIODevice::ReadOnly), "app/MainWindow.hpp read");
  static const QRegularExpression FRIEND(QStringLiteral("^\\s*friend\\s+(?:class|struct)\\s+([\\w:]+)\\s*;"));
  QSet<QString> friends;
  for (const QByteArray& raw : mw.readAll().split('\n'))
    if (const auto m = FRIEND.match(QString::fromUtf8(raw)); m.hasMatch()) friends.insert(m.captured(1));
  const QSet<QString> frozen = setOf(FRIENDS, int(std::size(FRIENDS)));
  QSet<QString> added = friends, gone = frozen;
  added.subtract(frozen);
  gone.subtract(friends);
  for (const QString& f : added) std::printf("  new friend: %s\n", qPrintable(f));
  check(added.isEmpty(), "MainWindow gains no friend");
  for (const QString& f : gone) std::printf("  gone friend still listed: %s\n", qPrintable(f));
  check(gone.isEmpty(), "the frozen friend list shrinks with MainWindow's");

  std::printf(failures ? "\nFAILED (%d)\n" : "\nOK\n", failures);
  return failures ? 1 : 0;
}
