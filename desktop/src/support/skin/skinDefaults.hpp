#pragma once
// The look a skin's word stores (common/config/webcore.json … creed.json `look`), read once from the qrc, and the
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
  // wears ("light" | "dark"; empty = the user's, as browser adopt.js reads `theme`); `offToast` is its `strings.off`.
  struct SkinLook { QString motionMode; std::optional<QString> drawing; QString accent; QString theme; QString offToast; };

  inline SkinLook readSkinLook(const QString& path) {
    QFile f(path);
    const QJsonObject root = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    const QJsonObject look = root.value("look").toObject();
    const QJsonObject motion = look.value("motion").toObject();
    const QJsonValue drawing = motion.value("drawing");
    const std::optional<QString> style = drawing.isBool() ? std::optional<QString>(drawing.toBool() ? "particles" : "none")
        : drawing.isString() ? std::optional<QString>(drawing.toString()) : std::nullopt;
    return {motion.value("mode").toString(), style, look.value("accent").toString(), look.value("theme").toString(),
            root.value("strings").toObject().value("off").toString()};
  }

  // A skin's own; the default stores none.
  inline const SkinLook& skinLook(Skin s) {
    static const SkinLook webcore = readSkinLook(QStringLiteral(":/config/webcore.json"));
    static const SkinLook aqua = readSkinLook(QStringLiteral(":/config/aqua.json"));
    static const SkinLook retrowave = readSkinLook(QStringLiteral(":/config/retrowave.json"));
    static const SkinLook vice = readSkinLook(QStringLiteral(":/config/vice.json"));
    static const SkinLook destiny = readSkinLook(QStringLiteral(":/config/destiny.json"));
    static const SkinLook creed = readSkinLook(QStringLiteral(":/config/creed.json"));
    static const SkinLook playstencil = readSkinLook(QStringLiteral(":/config/playstencil.json"));
    static const SkinLook feelstencil = readSkinLook(QStringLiteral(":/config/feelstencil.json"));
    static const SkinLook none;
    switch (s) {
      case Skin::WEBCORE: return webcore;
      case Skin::AQUA: return aqua;
      case Skin::RETROWAVE: return retrowave;
      case Skin::VICE: return vice;
      case Skin::DESTINY: return destiny;
      case Skin::CREED: return creed;
      case Skin::PLAYSTENCIL: return playstencil;
      case Skin::FEELSTENCIL: return feelstencil;
      case Skin::DEFAULT: break;
    }
    return none;
  }

  // `theme`: the Appearance mode — the skin's face while it wears one, else the app's "system" (browser defaultThemeMode).
  struct SkinDefaults { QString motionMode; QString drawing; QString accent; QString theme; };

  inline SkinDefaults skinDefaults(Skin s = skin()) {
    if (s == Skin::DEFAULT) return {APP_MOTION, APP_DRAWING, gui::DEFAULT_ACCENT_KEY, QStringLiteral("system")};
    const SkinLook& l = skinLook(s);
    return {l.motionMode, l.drawing.value_or(QString(APP_DRAWING)), l.accent,
            l.theme.isEmpty() ? QStringLiteral("system") : l.theme};
  }

}  // namespace stencil::support
