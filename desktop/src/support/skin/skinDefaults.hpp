#pragma once
// The look a skin's word stores (common/config/webcore.json, aqua.json, retrowave.json, vice.json `look`), read once from the qrc, and the
// defaults a reset returns to: under the session skin, that look, else the app's own. Read when the reset lands,
// so the skin on then decides. Browser twin: ui/skin/defaults.js.
#include "../skinPrefs.hpp"
#include "../theme/accentDefaults.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <optional>

namespace stencil::support {

  // The app's own (browser ui/motion/motionPrefs.js DEFAULT_MOTION_MODE / DEFAULT_DRAWING_ANIMATIONS).
  inline constexpr char APP_MOTION[] = "particles";
  inline constexpr char APP_DRAWING[] = "particles";

  // A word's look: its motion mode, its drawing style (unset = left alone), its preset accent and the face it
  // wears ("light" | "dark"; empty = the user's, as browser adopt.js reads `theme`).
  struct SkinLook { QString motionMode; std::optional<QString> drawing; QString accent; QString theme; };

  inline SkinLook readSkinLook(const QString& path) {
    QFile f(path);
    const QJsonObject look = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object().value("look").toObject() : QJsonObject();
    const QJsonObject motion = look.value("motion").toObject();
    const QJsonValue drawing = motion.value("drawing");
    const std::optional<QString> style = drawing.isBool() ? std::optional<QString>(drawing.toBool() ? "particles" : "none")
        : drawing.isString() ? std::optional<QString>(drawing.toString()) : std::nullopt;
    return {motion.value("mode").toString(), style, look.value("accent").toString(), look.value("theme").toString()};
  }

  // WEBCORE's, AQUA's, RETROWAVE's or VICE's; the default stores none.
  inline const SkinLook& skinLook(Skin s) {
    static const SkinLook webcore = readSkinLook(QStringLiteral(":/config/webcore.json"));
    static const SkinLook aqua = readSkinLook(QStringLiteral(":/config/aqua.json"));
    static const SkinLook retrowave = readSkinLook(QStringLiteral(":/config/retrowave.json"));
    static const SkinLook vice = readSkinLook(QStringLiteral(":/config/vice.json"));
    static const SkinLook none;
    return s == Skin::WEBCORE ? webcore : s == Skin::AQUA ? aqua : s == Skin::RETROWAVE ? retrowave : s == Skin::VICE ? vice : none;
  }

  struct SkinDefaults { QString motionMode; QString drawing; QString accent; };

  inline SkinDefaults skinDefaults(Skin s = skin()) {
    if (s == Skin::DEFAULT) return {APP_MOTION, APP_DRAWING, gui::DEFAULT_ACCENT_KEY};
    const SkinLook& l = skinLook(s);
    return {l.motionMode, l.drawing.value_or(QString(APP_DRAWING)), l.accent};
  }

}  // namespace stencil::support
