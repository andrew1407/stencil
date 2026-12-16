const std = @import("std");
const pair_build = @import("build/pair.zig");
const stb_build = @import("build/stb.zig");

// Source list for the shared C++ core — the CLI recompiles it rather than linking core's CMake
// static library. Held to STENCIL_CORE_SOURCES in ../core/CMakeLists.txt by tools/repo/coreLists.mjs.
const core_sources = [_][]const u8{
    "geometry/pointMath.cpp",
    "geometry/hitTest.cpp",
    "geometry/cropGeometry.cpp",
    "geometry/cropSnap.cpp",
    "geometry/lineChain.cpp",
    "color/color.cpp",
    "color/colorNames.cpp",
    "raster/imageOps.cpp",
    "raster/rasterize.cpp",
    "raster/strokeCoverage.cpp",
    "raster/markers.cpp",
    "raster/imageFilter.cpp",
    "raster/downscale.cpp",
    "parse/formulaContext.cpp",
    "parse/formulaParser.cpp",
    "parse/formulaProgram.cpp",
    "parse/DurationParser.cpp",
    "parse/lengthTokens.cpp",
    "parse/cropSpec.cpp",
    "page/pageMetrics.cpp",
    "page/localeUnit.cpp",
    "format/tooltipRows.cpp",
    "format/logoBanner.cpp",
    "state/HistoryStack.cpp",
    "state/lineMerge.cpp",
    "state/ProjectsStore.cpp",
    "state/nameFold.cpp",
    "state/zoomPan.cpp",
    "state/holdDraw.cpp",
    "script/diagnostics.cpp",
    "script/lexer.cpp",
    "script/parser.cpp",
    "script/values.cpp",
    "script/args.cpp",
    "script/crop.cpp",
    "script/lineStyle.cpp",
    "script/templates.cpp",
    "script/undo.cpp",
    "script/program/scriptHistory.cpp",
    "script/lower.cpp",
    "script/program/scriptProgram.cpp",
    "script/dump.cpp",
    "json/jsText.cpp",
    "json/jsNumber.cpp",
    "json/jsonValue.cpp",
    "json/jsonScan.cpp",
    "json/jsonReader.cpp",
    "json/jsonWriter.cpp",
    "opplan/planGrammars.cpp",
    "opplan/planPath.cpp",
    "opplan/planSchema.cpp",
    "opplan/planSchemaCheck.cpp",
    "opplan/planChecks.cpp",
    "opplan/planFields.cpp",
    "opplan/planRules.cpp",
    "opplan/planResult.cpp",
    "opplan/planWalker.cpp",
    "opplan/planWalkerAsk.cpp",
    "opplan/planWalk.cpp",
    "cliApi.cpp",
};

// Core group dirs (relative to ../core) put on the include path so the core's bare
// cross-group includes ("cropGeometry.hpp") resolve. Mirrors STENCIL_CORE_INCLUDE_DIRS.
const core_include_dirs = [_][]const u8{
    "../core",
    "../core/abi",
    "../core/geometry",
    "../core/raster",
    "../core/color",
    "../core/parse",
    "../core/page",
    "../core/format",
    "../core/state",
    "../core/state/generated",
    "../core/script",
    "../core/script/program",
    "../core/json",
    "../core/opplan",
};

// Wire the C/C++ sources + include paths shared by the exe and test builds onto a
// module: the C++ core (codec-free) and the stb single-header image codecs.
fn wireNative(b: *std.Build, mod: *std.Build.Module, stb: *std.Build.Dependency, pair: ?pair_build.Libs) void {
    mod.link_libcpp = true; // the core's STL (containers, strings) needs the C++ runtime
    // ".." resolves the C ABI header as "core/cliApi.h"; the core group dirs resolve the
    // core's bare cross-group includes; the stb dependency dir resolves "stb_*.h".
    mod.addIncludePath(b.path(".."));
    for (core_include_dirs) |dir| mod.addIncludePath(b.path(dir));
    mod.addIncludePath(stb.path("."));
    // ReleaseSmall shrinks the Zig code only: C/C++ keep ReleaseFast's -O2 (the later flag wins
    // over Zig's -Os), so the core and codec objects stay byte-identical to a ReleaseFast build.
    const small = mod.optimize == .small;
    mod.addCSourceFiles(.{
        .root = b.path("../core"),
        .files = &core_sources,
        .flags = if (small) &.{ "-std=c++17", "-O2" } else &.{"-std=c++17"},
    });
    // Canonical shared static data from common/config, embeddable via
    // @embedFile("<name>") (cross-tree paths need an anonymous import).
    mod.addAnonymousImport("accents.json", .{ .root_source_file = b.path("../common/config/accents.json") });
    mod.addAnonymousImport("colorNames.json", .{ .root_source_file = b.path("../common/config/colorNames.json") });
    mod.addAnonymousImport("blockedRanges.json", .{ .root_source_file = b.path("../common/config/net/blockedRanges.json") });
    mod.addAnonymousImport("constants.json", .{ .root_source_file = b.path("../common/config/constants.json") });
    mod.addAnonymousImport("mediaTypes.json", .{ .root_source_file = b.path("../common/config/mediaTypes.json") });
    mod.addAnonymousImport("themeTokens.json", .{ .root_source_file = b.path("../common/config/themeTokens.json") });
    mod.addAnonymousImport("systemPrompt.json", .{ .root_source_file = b.path("../common/config/llm/systemPrompt.json") });
    mod.addAnonymousImport("opRegistry.json", .{ .root_source_file = b.path("../common/config/llm/opRegistry.json") });
    mod.addAnonymousImport("providers.json", .{ .root_source_file = b.path("../common/config/llm/providers.json") });
    mod.addAnonymousImport("skins.json", .{ .root_source_file = b.path("../common/config/console/skins.json") });
    mod.addAnonymousImport("fx.json", .{ .root_source_file = b.path("../common/config/console/fx.json") });
    mod.addAnonymousImport("motion.json", .{ .root_source_file = b.path("../common/config/motion.json") });
    mod.addAnonymousImport("launchQuery.json", .{ .root_source_file = b.path("../common/config/launchQuery.json") });
    mod.addAnonymousImport("about.json", .{ .root_source_file = b.path("../common/config/about.json") });
    mod.addAnonymousImport("pair.json", .{ .root_source_file = b.path("../common/config/pair.json") });
    // `--version` reads build.zig.zon's own field, the one copy tools/repo/versions.mjs bumps.
    const about = b.addOptions();
    about.addOption([]const u8, "version", @import("build.zig.zon").version);
    about.addOption(bool, "pair", pair != null);
    mod.addOptions("build_options", about);
    if (pair) |libs| pair_build.link(mod, libs);
    // stb's DECODER (untrusted input) keeps UBSan on; regex_shim owns the POSIX regex_t for
    // the --source-name filter (Zig can't embed the opaque translated regex_t by value).
    const max_side = stb_build.imageMaxSideFlag(b);
    mod.addCSourceFiles(.{
        .root = b.path("src"),
        .files = &.{ "media/stb_read_impl.c", "scrape/regex_shim.c" },
        .flags = if (small) &.{ "-std=c11", "-O2", max_side } else &.{ "-std=c11", max_side },
    });
    // stb's JPEG encoder relies on signed-shift wraparound; Zig instruments C with UBSan in Debug
    // and would trap on it. Its own TU so the exemption never reaches the decoder.
    mod.addCSourceFiles(.{
        .root = b.path("src"),
        .files = &.{"media/stb_write_impl.c"},
        .flags = if (small) &.{ "-std=c11", "-fno-sanitize=undefined", "-O2" } else &.{ "-std=c11", "-fno-sanitize=undefined" },
    });
}

/// The panic probe: main.zig's panic handler in a process tests/console/panic_pty_test.zig runs on a pty.
/// That test is its own binary: it asserts on a pty's fds, which no other suite's native threads may share.
fn addPanicProbe(b: *std.Build, target: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode, stb: *std.Build.Dependency, test_step: *std.Build.Step) void {
    const probe_mod = b.createModule(.{ .root_source_file = b.path("probe_root.zig"), .target = target, .optimize = optimize });
    wireNative(b, probe_mod, stb, null);
    const probe = b.addExecutable(.{ .name = "stencil-panic-probe", .root_module = probe_mod });
    const options = b.addOptions();
    options.addOptionPath("panic_probe", probe.getEmittedBin());
    const pty_mod = b.createModule(.{ .root_source_file = b.path("tests/console/panic_pty_test.zig"), .target = target, .optimize = optimize, .link_libc = true });
    pty_mod.addOptions("test_options", options);
    test_step.dependOn(&b.addRunArtifact(b.addTest(.{ .root_module = pty_mod })).step);
}

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});
    // Release packaging passes -Dstrip=true: no debug info in a downloaded binary.
    const strip = b.option(bool, "strip", "Strip debug info from the CLI binary") orelse false;
    const pair_on = b.option(bool, "pair", "Pair over WebRTC (libdatachannel + mbedTLS); default on") orelse pair_build.default(target.result);
    const pair = if (pair_on) pair_build.libraries(b, target) else null;

    // stb_image / stb_image_write: public-domain single-header C codecs (build.zig.zon).
    const stb = b.dependency("stb", .{});

    const exe_mod = b.createModule(.{
        .root_source_file = b.path("src/main.zig"),
        .target = target,
        .optimize = optimize,
        .strip = strip,
    });
    wireNative(b, exe_mod, stb, pair);

    const exe = b.addExecutable(.{ .name = "stencil", .root_module = exe_mod });
    b.installArtifact(exe);

    const run_cmd = b.addRunArtifact(exe);
    run_cmd.step.dependOn(b.getInstallStep());
    run_cmd.addPassthruArgs();
    const run_step = b.step("run", "Run the stencil CLI");
    run_step.dependOn(&run_cmd.step);

    // test_root.zig pulls in the inline unit tests (via src/main.zig) and the ones under tests/;
    // rooting at cli/ lets the tests/ files import the src/ modules.
    const test_mod = b.createModule(.{
        .root_source_file = b.path("test_root.zig"),
        .target = target,
        .optimize = optimize,
    });
    wireNative(b, test_mod, stb, pair);
    // The 16x12 sample every surface's tests share; read at run time from ../common/samples too.
    test_mod.addAnonymousImport("sample.png", .{ .root_source_file = b.path("../common/samples/sample.png") });
    // `-Dclipboard-live` compiles in the live system-clipboard tests (they need a desktop session and
    // replace what the clipboard holds), and reruns them every time: the session is no cache input.
    const clipboard_live = b.option(bool, "clipboard-live", "Also run the live system-clipboard tests") orelse false;
    const test_options = b.addOptions();
    test_options.addOption(bool, "clipboard_live", clipboard_live);
    test_mod.addOptions("test_options", test_options);

    const unit_tests = b.addTest(.{ .root_module = test_mod });
    const run_tests = b.addRunArtifact(unit_tests);
    run_tests.has_side_effects = clipboard_live;
    const test_step = b.step("test", "Run the stencil CLI unit + integration tests");
    test_step.dependOn(&run_tests.step);
    if (target.result.os.tag != .windows) addPanicProbe(b, target, optimize, stb, test_step);

    // `zig fmt --check` over every Zig file; `test` depends on it, so CI fails on an unformatted one.
    const fmt = b.addFmt(.{ .paths = b.pathList(&.{ "build.zig", "build", "test_root.zig", "bench_root.zig", "probe_root.zig", "src", "tests" }), .check = true });
    const fmt_step = b.step("fmt", "Check that every Zig file is zig fmt clean (fix with `zig fmt .`)");
    fmt_step.dependOn(&fmt.step);
    test_step.dependOn(&fmt.step);

    // `zig build bench` prints timings, it does not assert them, so it is deliberately out of `test`.
    // ReleaseSmall whatever the top-level optimize choice, so the numbers reflect a shipped build.
    const bench_mod = b.createModule(.{
        .root_source_file = b.path("bench_root.zig"),
        .target = target,
        .optimize = .small,
    });
    wireNative(b, bench_mod, stb, null);
    const bench_exe = b.addExecutable(.{ .name = "stencil-bench", .root_module = bench_mod });
    const run_bench = b.addRunArtifact(bench_exe);
    run_bench.addPassthruArgs();
    const bench_step = b.step("bench", "Run the stencil CLI pipeline benchmark");
    bench_step.dependOn(&run_bench.step);
}
