// The thickness and point-size ranges (support/control/lineLimits.hpp) come from
// common/config/constants.json LIMITS; the value read and the no-qrc fallback agree with it.
#include "lineLimits.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

#include "../check.hpp"

namespace {
  int tableValue(const char* key) {
    QFile f(QStringLiteral(":/config/constants.json"));
    if (!f.open(QIODevice::ReadOnly)) return -1;
    return QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("LIMITS")).toObject()
        .value(QLatin1String(key)).toInt(-1);
  }

  void pin(const char* key, int read, int fallback) {
    const QByteArray what = QByteArray("LIMITS.") + key;
    check(tableValue(key) == read, (what + " is read from constants.json").constData());
    check(fallback == read, (what + " falls back to the table's value").constData());
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  namespace limits = stencil::support::lineLimits;
  const limits::Table& t = limits::table();
  const limits::Table f;
  pin("thickMin", t.thickMin, f.thickMin);
  pin("thickMax", t.thickMax, f.thickMax);
  pin("pointMin", t.pointMin, f.pointMin);
  pin("pointMax", t.pointMax, f.pointMax);
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
