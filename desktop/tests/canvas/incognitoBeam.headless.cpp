// Neon's incognito beam (canvas/overlay/incognitoBeam.hpp): its numbers are motion.json's BEAM_* keys, and the
// struct's fallbacks agree with the table. Browser twin: js/ui/canvas/incognitoBeam.js reads the same keys.
#include "incognitoBeam.hpp"

#include <QCoreApplication>
#include <cstdio>

#include "../support/check.hpp"

namespace {
  double tableValue(const char* key) {
    QFile f(QStringLiteral(":/config/motion.json"));
    if (!f.open(QIODevice::ReadOnly)) return -1;
    return QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("ui")).toObject()
        .value(QLatin1String(key)).toDouble(-1);
  }

  void pin(const char* key, double read, double fallback) {
    check(tableValue(key) == read, (QByteArray(key) + " is read from motion.json").constData());
    check(fallback == read, (QByteArray(key) + " falls back to the table's value").constData());
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  namespace ib = stencil::gui::incognitoBeam;
  const ib::Tune& t = ib::tune();
  const ib::Tune f;
  pin("BEAM_MS", t.ms, f.ms);
  pin("BEAM_BAND_PX", t.bandPx, f.bandPx);
  pin("BEAM_TRAIL_PX", t.trailPx, f.trailPx);
  pin("BEAM_HEAD_PX", t.headPx, f.headPx);
  pin("BEAM_FADE_AT", t.fadeAt, f.fadeAt);
  check(t.fadeAt > 0 && t.fadeAt < 1, "the fade starts inside the run");
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
