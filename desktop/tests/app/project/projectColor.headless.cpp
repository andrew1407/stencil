// Headless round-trip check for the per-project accent `color` field (fileStore::projectToJson <->
// projectFromJson): the desktop emits and reads back the SAME "color" the browser/CLI/server carry, and
// omits it from the JSON when empty so a plain project's bytes are unchanged. Mirrors the browser's
// projectsStore color persistence and the server ProjectRecord.Color. Built only when Qt is present.
#include "fileStore.hpp"
#include <QCoreApplication>
#include <QJsonObject>
#include <QtNumeric>
#include <cstdio>

using namespace stencil::gui;

#include "../../support/check.hpp"

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);

  // A project with no colour → the "color" key is omitted (byte-stable with old files).
  {
    Project pr;
    pr.meta.id = "p1";
    pr.meta.name = "Bare";
    const QJsonObject o = fileStore::projectToJson(pr);
    check(!o.contains("color"), "empty colour: no color key emitted");
    const Project r = fileStore::projectFromJson(o);
    check(r.meta.color.empty(), "empty colour: round-trips empty");
  }

  // A project WITH a colour → emitted + round-trips unchanged (lower-case "#rrggbb").
  {
    Project pr;
    pr.meta.id = "p2";
    pr.meta.name = "Tinted";
    pr.meta.color = "#3366ff";
    const QJsonObject o = fileStore::projectToJson(pr);
    check(o.value("color").toString() == "#3366ff", "colour emitted as #rrggbb");
    const Project r = fileStore::projectFromJson(o);
    check(r.meta.color == "#3366ff", "colour round-trips");
  }

  // A record missing the key (legacy / no-colour) parses to an empty colour.
  {
    QJsonObject o;
    o["id"] = "p3";
    o["name"] = "Legacy";
    const Project r = fileStore::projectFromJson(o);
    check(r.meta.color.empty(), "absent color key → empty colour");
  }

  // Provenance (fromFile): omitted when false, emitted + round-trips when true (drives the
  // bronze projects-list outline for .stencil-opened projects).
  {
    Project bare;
    bare.meta.id = "p4";
    bare.meta.name = "Local";
    check(!fileStore::projectToJson(bare).contains("fromFile"), "fromFile omitted when false");

    Project fromFile;
    fromFile.meta.id = "p5";
    fromFile.meta.name = "FromStencil";
    fromFile.meta.fromFile = true;
    const QJsonObject o = fileStore::projectToJson(fromFile);
    check(o.value("fromFile").toBool(), "fromFile emitted when true");
    check(fileStore::projectFromJson(o).meta.fromFile, "fromFile round-trips");
  }

  // The linked .stencil (linkedFile): omitted when empty, round-trips when set — the registry row
  // the CLI's /desktopsync reads.
  {
    Project plain;
    plain.meta.id = "p6";
    check(!fileStore::projectToJson(plain).contains("linkedFile"), "linkedFile omitted when empty");
    Project linked;
    linked.meta.id = "p7";
    linked.linkedFile = "/tmp/a.stencil";
    const QJsonObject o = fileStore::projectToJson(linked);
    check(o.value("linkedFile").toString() == "/tmp/a.stencil", "linkedFile emitted when set");
    check(fileStore::projectFromJson(o).linkedFile == "/tmp/a.stencil", "linkedFile round-trips");
  }

  // expiresAt reads as the core's stored stamp, as the browser's projectPeriods.expiryStamp does:
  // no number = 0 (kept forever); negative, under 1 ms or non-finite = -1 (expired); later clamped.
  {
    const auto read = [](const QJsonValue& v) {
      QJsonObject o;
      o["id"] = "p8";
      o["expiresAt"] = v;
      return fileStore::projectFromJson(o).meta.expiresAt;
    };
    check(read(QJsonValue()) == 0 && read(QStringLiteral("123")) == 0 && read(true) == 0, "no number: kept forever");
    check(read(-5.0) == -1 && read(0.5) == -1 && read(qInf()) == -1, "negative, tiny, non-finite: expired");
    check(read(1e300) == stencil::core::ProjectsStore::MAX_STAMP, "a later stamp is clamped");
    check(read(1700000000000.0) == 1700000000000LL && read(0.0) == 0, "a date and 0 read as they are");
  }

  std::printf("%s (%d failure(s))\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
