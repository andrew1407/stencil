#pragma once
// What the session skins' sheets share (retrowave/sheet.cpp, vice/sheet.cpp): a colour in a sheet's spelling, the
// accent a sheet is built for, a base token's alias among a skin's own tokens, and a Palette kept per face.
#include "../skinPrefs.hpp"
#include "../theme/theme.hpp"

#include <QColor>
#include <QString>

#include <cstring>
#include <utility>

namespace stencil::support {

  inline QString skinRgba(const QColor& c) {
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alphaF(), 0, 'f', 3);
  }

  // `accentKey`'s primary; '' = the session's accent, the default where none is set yet.
  inline QColor skinAccentOr(const QString& accentKey) {
    return accentKey.isEmpty() ? (skinAccent().isValid() ? skinAccent() : QColor(stencil::gui::DEFAULT_ACCENT_HEX))
                               : stencil::gui::accentPrimary(accentKey);
  }

  // The member of `t` the table names for `css`; invalid for a token the skin leaves alone.
  template <typename Tokens, std::size_t N>
  QColor skinAlias(const std::pair<const char*, QColor Tokens::*> (&aliases)[N], const Tokens& t, const char* css) {
    for (const auto& [name, member] : aliases)
      if (std::strcmp(name, css) == 0) return t.*member;
    return QColor();
  }

  // A skin's Palette per face, built again only when the accent it was built for has changed.
  struct FacePalettes {
    stencil::gui::Palette palettes[2];
    QRgb accents[2] = {0, 0};
    bool built[2] = {false, false};

    template <typename Build>
    const stencil::gui::Palette& of(bool dark, const QColor& accent, Build build) {
      const int face = dark ? 1 : 0;
      if (!built[face] || accents[face] != accent.rgb()) {
        palettes[face] = build();
        accents[face] = accent.rgb();
        built[face] = true;
      }
      return palettes[face];
    }
  };

}  // namespace stencil::support
