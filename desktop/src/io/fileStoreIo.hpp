#pragma once
// The state dir, the atomic JSON read/write and the crop-rect and image-turn codecs, private to the
// fileStore*.cpp TUs.
#include "fileStore.hpp"
#include "deferredWrite.hpp"

#include <QFile>
#include <QJsonObject>
#include <QJsonDocument>
#include <QLocale>
#include <QStandardPaths>
#include <QString>
#include <cmath>

namespace stencil::gui {


  // Baked at build time to <repo>/desktop/.stencil (see CMakeLists), else the per-user
  // config dir. The env var wins over both: ctest points it at an isolated dir.
#ifdef STENCIL_STATE_DIR
  inline QString baseDir() {
    const QString env = qEnvironmentVariable("STENCIL_STATE_DIR");
    return env.isEmpty() ? QString(STENCIL_STATE_DIR) : env;
  }
#else
  inline QString baseDir() {
    const QString env = qEnvironmentVariable("STENCIL_STATE_DIR");
    return env.isEmpty()
               ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
               : env;
  }
#endif

  // Atomic (temp + rename); `ownerOnly` narrows it to 0600 (settings holds the key).
  inline bool writeJson(const QString& path, const QJsonDocument& doc, bool ownerOnly = false) {
    return deferredWrite::atomic(path, doc.toJson(QJsonDocument::Indented), ownerOnly);
  }

  inline QJsonDocument readJson(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll());
  }

  inline QJsonObject cropRectToJson(const core::CropRect& r) {
    QJsonObject o;
    o["x"] = r.x;
    o["y"] = r.y;
    o["w"] = r.width;
    o["h"] = r.height;
    return o;
  }

  // {x,y,w,h}, or the legacy {x,y,width,height} projects saved before the rename carry (canonical keys winning), as the
  // browser's normalizeCropRect reads it (common/fixtures/layout/_schema.md).
  inline core::CropRect cropRectFromJson(const QJsonObject& o) {
    const double w = o.contains("w") ? o.value("w").toDouble() : o.value("width").toDouble();
    const double h = o.contains("h") ? o.value("h").toDouble() : o.value("height").toDouble();
    return {o.value("x").toDouble(), o.value("y").toDouble(), w, h};
  }

  // `imageTurn` {degrees, dx, dy}: written only for a turned picture; read only as three finite numbers
  // (degrees normalized), anything else no turn. Browser twin: image/turn.js readTurn.
  inline QJsonObject turnToJson(const core::Turn& t) {
    return {{QStringLiteral("degrees"), t.degrees}, {QStringLiteral("dx"), t.dx}, {QStringLiteral("dy"), t.dy}};
  }
  inline core::Turn turnFromJson(const QJsonValue& v) {
    const QJsonObject o = v.toObject();
    const QJsonValue d = o.value(QStringLiteral("degrees")), x = o.value(QStringLiteral("dx")), y = o.value(QStringLiteral("dy"));
    if (!d.isDouble() || !x.isDouble() || !y.isDouble()) return {};
    if (!std::isfinite(d.toDouble()) || !std::isfinite(x.toDouble()) || !std::isfinite(y.toDouble())) return {};
    const core::Turn t{core::normalizeDegrees(d.toDouble()), x.toDouble(), y.toDouble()};
    return core::isTurned(t) ? t : core::Turn{};
  }

}  // namespace stencil::gui


