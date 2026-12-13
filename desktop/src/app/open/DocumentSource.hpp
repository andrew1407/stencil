#pragma once
#include "fileStore.hpp"   // core::CropRect

#include <QByteArray>
#include <QString>

namespace stencil::gui {

  // How the Open-Image stage asked the next picture to be cropped.
  struct QuickCropOpts {
    enum class Mode { AUTO, PAGE, NONE };
    Mode mode = Mode::AUTO;
    bool landscape = false;
    QString page;
    // The Open-Image crop stage's rect in original-image px; width 0 = none dragged, so the page-aspect crop centres.
    core::CropRect rect;
    static QuickCropOpts none() { return {Mode::NONE, false, QString(), {}}; }
  };

  // Where the open picture came from — its provenance, its untouched bytes, a blank's fill — and
  // what the next load was asked to carry: provenance, a server target, a crop, a layout.
  struct DocumentSource {
    QString currentSource;
    QString currentResource;
    QByteArray sourceBytes;
    QString sourceExt;
    QString blankColor;
    QString pendingProvSource;
    QString pendingProvResource;
    QString pendingServerTarget;
    QuickCropOpts pendingCrop;
    QString pendingLaunchLayout;
    bool pendingLaunchStrict = false;   // the pending layout URL came from a link: fetched strict
    QString pendingLaunchLayoutJson;
    // The canvas picture generation the window's MediaLoader open and the boot restore began under;
    // while the canvas still stands at `sessionLoad`, the restore is decoding and holds the first show.
    quint64 mediaLoad = 0;
    quint64 sessionLoad = 0;
    bool revealHeld = false;
    // Pictures asked for that never landed (a failed fetch, decode or read): a linked script stops
    // waiting for its picture when this moves.
    quint64 loadFailures = 0;

    // A new picture's provenance, whole: where it came from and a blank's fill ("" for a picture), so
    // nothing of the picture before it (a blank's colour above all) carries into this one.
    void setOrigin(const QString& source, const QString& resource, const QString& fill = {}) {
      currentSource = source;
      currentResource = resource;
      blankColor = fill;
    }

    void setBytes(const QByteArray& bytes, const QString& ext) {
      sourceBytes = bytes;
      sourceExt = ext.trimmed().toLower();
    }
  };

}  // namespace stencil::gui
