#pragma once
// ThemePainter's private seam: what one session skin differs in, shared by its two skin units (ThemePainterSkins.cpp,
// ThemePainterSkinScene.cpp) and included by nothing else.
#include "ThemePainter.hpp"
#include "../../support/skin/skinTable.hpp"
#include "../../support/skinPrefs.hpp"

#include <QImage>
#include <QLatin1String>
#include <QString>
#include <QVector>
#include <optional>

namespace stencil::gui {

  struct SkinShow {
    support::Skin skin;
    QLatin1String name;         // the key fileStore::saveSkin keeps
    QString motionMode;   // the look the word stores (support::skinLook)
    std::optional<QString> drawing;
    QString accent;
    QString theme;        // the face the word wears ("light" | "dark"), empty = the user's
    void (*applyLook)(bool isOn);
    QString (*projectName)();
    QImage (*paint)();
    QVector<support::WordLine> (*words)(int w, int h);
    void (ThemePainter::*wear)(bool isOn);   // the window's own share, before the restyle
    int sceneVersion = 0;   // > 0: the scene reopens only the project it made for this picture (browser skin/scene.js)
  };

}  // namespace stencil::gui
