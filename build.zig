// Games share Fieldwork's target, engine, SDL and host shader compiler.
// Each runtime has a private directory so shader overrides cannot leak.
const std = @import("std");
const Build = std.Build;
const Step = Build.Step;
const Compile = Step.Compile;
const Path = Build.LazyPath;
const files = @import("fieldwork").files;
const world_build = @import("tools/world_build.zig");
const Strings = files.Strings;
const flags = &.{ "-std=gnu11", "-Wall", "-Wextra" };
const shift = "second-shift";
const kit = "weapon-kit";
const comic = kit ++ "/comic";

const Project = struct {
    b: *Build,
    target: Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    fw: *Build.Dependency,
    catalog: Path,
    weapons: Path,

    fn module(p: Project, sources: Strings) *Build.Module {
        const b = p.b;
        const m = b.createModule(.{ .target = p.target, .optimize = p.optimize, .link_libc = true, .sanitize_c = .off });
        if (p.optimize == .ReleaseFast or p.optimize == .ReleaseSmall) m.addCMacro("NDEBUG", "1");
        m.addIncludePath(p.fw.namedLazyPath("sdl-headers"));
        m.addIncludePath(p.fw.artifact("fieldwork").getEmittedIncludeTree());
        m.addIncludePath(b.path(kit));
        m.addIncludePath(b.path(shift));
        m.addIncludePath(p.catalog.dirname());
        if (sources.len != 0) m.addCSourceFiles(.{ .files = sources, .flags = flags });
        return m;
    }

    fn link(p: Project, m: *Build.Module) void {
        m.linkLibrary(p.fw.artifact("fieldwork"));
        m.linkLibrary(p.fw.artifact("SDL3"));
        if (p.target.result.os.tag == .windows) m.linkSystemLibrary("ws2_32", .{});
    }

    fn entities(p: Project, m: *Build.Module, input: Path, name: []const u8) Path {
        const b = p.b;
        const host = b.createModule(.{ .target = b.graph.host, .optimize = .ReleaseSmall, .link_libc = true });
        host.addIncludePath(p.fw.artifact("fieldwork").getEmittedIncludeTree());
        host.addCMacro("WRITE_CATALOG", "1");
        for ([_]*Build.Module{ host, m }) |mod| {
            mod.addIncludePath(input.dirname());
            mod.addCMacro("GAME_ENTITIES", b.fmt("\"{s}\"", .{name}));
            mod.addCSourceFile(.{ .file = b.path("editor_catalog.c"), .flags = flags });
        }
        const tool = b.addExecutable(.{ .name = "game-catalog", .root_module = host });
        return b.addRunArtifact(tool).addOutputFileArg("fieldwork.entities");
    }
};

const Runtime = struct {
    p: Project,
    dir: []const u8,
    data: *Step,
    manifest: *std.ArrayList([]const u8),

    fn init(p: Project, dir: []const u8) Runtime {
        const b = p.b;
        const manifest = b.allocator.create(std.ArrayList([]const u8)) catch @panic("OOM");
        manifest.* = .empty;
        return .{ .p = p, .dir = dir, .manifest = manifest, .data = b.step(b.fmt("{s}-assets", .{dir}), b.fmt("Stage {s} assets and shaders", .{dir})) };
    }

    fn put(r: Runtime, source: Path, dest: []const u8) void {
        const b = r.p.b;
        r.manifest.append(b.allocator, dest) catch @panic("OOM");
        r.data.dependOn(&b.addInstallBinFile(source, b.pathJoin(&.{ r.dir, dest })).step);
    }

    fn copy(r: Runtime, source: Path, dest: []const u8, suffix: []const u8) void {
        const b = r.p.b;
        for (files.list(b, source, suffix, &.{})) |file|
            r.put(source.path(b, file), b.pathJoin(&.{ dest, file }));
    }

    fn path(r: Runtime, file: []const u8) []const u8 {
        const b = r.p.b;
        return b.getInstallPath(.bin, b.pathJoin(&.{ r.dir, file }));
    }

    fn exe(r: Runtime, step: *Step, name: []const u8, m: *Build.Module) *Compile {
        const b = r.p.b;
        r.p.link(m);
        const app = b.addExecutable(.{ .name = name, .root_module = m });
        const install = b.addInstallBinFile(app.getEmittedBin(), b.pathJoin(&.{ r.dir, app.out_filename }));
        step.dependOn(&install.step);
        step.dependOn(r.data);
        return app;
    }

    fn command(r: Runtime, step: *Step, app: *Compile, ready: *Step, args: Strings, test_run: bool) *Step.Run {
        const b = r.p.b;
        const cmd = b.addSystemCommand(&.{r.path(app.out_filename)});
        cmd.step.dependOn(ready);
        cmd.setCwd(.{ .cwd_relative = r.path("") });
        cmd.addArgs(args);
        if (test_run) {
            cmd.setEnvironmentVariable("FW_TEST_OFFSCREEN", "1");
            cmd.setEnvironmentVariable("SDL_AUDIO_DRIVER", "dummy");
            if (r.p.target.result.os.tag != .macos) cmd.setEnvironmentVariable("SDL_VIDEO_DRIVER", "offscreen");
            cmd.setEnvironmentVariable("DHOP", "0");
        } else if (b.args) |extra| cmd.addArgs(extra);
        step.dependOn(&cmd.step);
        return cmd;
    }
};

fn present(b: *Build, path: []const u8) bool {
    b.build_root.handle.access(b.graph.io, path, .{}) catch return false;
    return true;
}

fn fragment(b: *Build, file: []const u8, entry: []const u8) []const u8 {
    const code = files.read(b, file);
    const body = code[std.mem.indexOfScalar(u8, code, '\n').? + 1 ..];
    return std.mem.replaceOwned(u8, b.allocator, body, "void main", entry) catch @panic("OOM");
}

const Style = enum { stock, ink, station, closeup };
fn shaders(r: Runtime, style: Style) void {
    const b = r.p.b;
    const fw = r.p.fw;
    const ext = if (r.p.target.result.os.tag == .macos) "msl" else "spv";
    var stages: std.StringArrayHashMapUnmanaged(Path) = .empty;
    var includes: std.StringArrayHashMapUnmanaged(Path) = .empty;
    const station = style == .station or style == .closeup;
    const dirs = [_]Path{ fw.path("shaders"), b.path(comic), b.path(shift ++ "/shaders") };
    const count: usize = if (station) 3 else if (style == .ink) 2 else 1;
    for (dirs[0..count]) |root| {
        for (files.list(b, root, "", &.{})) |file| {
            if (std.mem.endsWith(u8, file, ".glsl")) includes.put(b.allocator, file, root.path(b, file)) catch @panic("OOM");
            if (std.mem.endsWith(u8, file, ".frag") or std.mem.endsWith(u8, file, ".vert"))
                stages.put(b.allocator, file, root.path(b, file)) catch @panic("OOM");
        }
    }
    const inc = b.addWriteFiles();
    if (station) {
        _ = inc.add("base.glsl", fragment(b, shift ++ "/shaders/pbr_map.frag", "void paintScene"));
        _ = inc.add("closeup.glsl", fragment(b, shift ++ "/underfoot/closeup.frag", "void backdrop"));
        stages.put(b.allocator, "pbr_map.frag", b.path(if (style == .closeup) shift ++ "/underfoot/closeup.frag" else shift ++ "/burrlings/debris.frag")) catch @panic("OOM");
        stages.put(b.allocator, "pbr_skinned.frag", b.path(shift ++ "/burrlings/skin.frag")) catch @panic("OOM");
        _ = inc.addCopyFile(b.path(shift ++ "/burrlings/pigment.glsl"), "pigment.glsl");
        _ = includes.orderedRemove("pigment.glsl");
    }
    for (includes.keys(), includes.values()) |name, src| _ = inc.addCopyFile(src, name);
    for (stages.keys(), stages.values()) |name, src| {
        const run = b.addRunArtifact(fw.artifact("fieldwork-shader"));
        run.addFileArg(src);
        const file = b.fmt("{s}.{s}", .{ name, ext });
        const output = run.addOutputFileArg(file);
        run.addDirectoryArg(inc.getDirectory());
        r.put(output, b.pathJoin(&.{ "shaders", file }));
    }
    r.put(fw.path("assets/ui/type.r8"), "assets/ui/type.r8");
}

fn recipes(b: *Build) struct { Path, Path } {
    const gen = b.addSystemCommand(&.{ "python3", "weapon-kit/compile_catalog.py" });
    gen.addDirectoryArg(b.path(kit ++ "/recipes"));
    const catalog = gen.addOutputFileArg("catalog.inc");
    gen.addArg("--assets");
    gen.addDirectoryArg(b.path(kit ++ "/assets"));
    gen.addArg("--entities");
    const weapons = gen.addOutputFileArg("weapons.inc");
    gen.addFileInput(b.path(kit ++ "/compile_catalog.py"));
    return .{ catalog, weapons };
}

fn stationData(r: Runtime, m: *Build.Module, common: *Build.Module) void {
    const b = r.p.b;
    const fx = world_build.translate(b, b.path(shift ++ "/sound_defs.h"), r.p.target, r.p.optimize);
    fx.addIncludePath(r.p.fw.artifact("fieldwork").getEmittedIncludeTree());
    m.addIncludePath(world_build.effects(b, r.p.fw.path("tools"), fx));
    const wire = world_build.translate(b, b.path(shift ++ "/network_state.h"), r.p.target, r.p.optimize);
    wire.addIncludePath(r.p.fw.artifact("fieldwork").getEmittedIncludeTree());
    wire.addIncludePath(b.path(kit));
    wire.addIncludePath(b.path(shift));
    m.addIncludePath(world_build.snapshots(b, r.p.fw.path("tools"), wire, "RogueState,RelayRoom,RogueWarden,RogueMinion,RogueBurst,Gib,Cargo"));
    const atlas = b.addSystemCommand(&.{ "python3", "second-shift/art/effect_atlas.py" });
    atlas.addFileInput(b.path("second-shift/art/effect_atlas.py"));
    r.put(atlas.addOutputFileArg("impacts.png"), "assets/effects/impacts.png");
    for ([_][]const u8{ "default.hrtf", "HRTF-NOTICE.txt", "HRTF-LICENSE.txt" }) |name|
        r.put(r.p.fw.path(b.fmt("assets/audio/{s}", .{name})), b.fmt("assets/audio/{s}", .{name}));
    var parts: std.Io.Writer.Allocating = .init(b.allocator);
    var models: std.Io.Writer.Allocating = .init(b.allocator);
    for ([_][]const u8{ kit ++ "/assets", shift ++ "/assets", shift ++ "/burrlings/assets", shift ++ "/burrlings/assets/gibs" }, 0..) |dir, i| {
        const sub = ([_][]const u8{ "", "", "burrlings/", "burrlings/gibs/" })[i];
        for (files.list(b, b.path(dir), ".glb", &.{})) |file| {
            const asset = b.fmt("assets/{s}{s}", .{ sub, file });
            r.put(b.path(dir).path(b, file), asset);
            const out = if (i == 2) &models else &parts;
            out.writer.print("\"{s}\",", .{asset}) catch @panic("OOM");
        }
    }
    m.addCMacro("STATION_PARTS", parts.written());
    m.addCMacro("STATION_MODELS", models.written());
    r.copy(b.path(shift ++ "/assets/maps"), "assets/maps", ".glb");
    r.copy(b.path(shift ++ "/assets/audio"), "assets/audio", ".wav");
    r.copy(b.path(shift ++ "/assets/audio/yard"), "assets/audio/yard", ".wav");
    r.put(r.p.entities(common, b.path(shift ++ "/entities.inc"), "entities.inc"), "fieldwork.entities");
    shaders(r, .station);
}

pub fn build(b: *Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});
    const single = b.option(bool, "single-pass-vulkan", "Skip redundant Vulkan probe") orelse true;
    const shader_only = b.option(bool, "shaders-only", "Only compile Rogue Shooter shaders, without requiring the target SDK") orelse false;
    const fw = b.dependency("fieldwork", .{ .target = target, .optimize = optimize, .client = true, .@"single-pass-vulkan" = single, .@"shaders-only" = shader_only });
    if (!shader_only) @import("tests/network/arena/relay.zig").add(b, fw, target, optimize);
    if (b.option(bool, "relay-only", "Configure only the standalone relay study") orelse false) return;
    const catalog, const weapons = recipes(b);
    const p = Project{ .b = b, .target = target, .optimize = optimize, .fw = fw, .catalog = catalog, .weapons = weapons };
    const r = Runtime.init(p, shift);
    if (shader_only) {
        shaders(r, .station);
        b.getInstallStep().dependOn(r.data);
        return;
    }
    const common = p.module(&.{ "weapon-kit/weapon.c", "second-shift/relay/play.c", "second-shift/relay/encounter.c", "second-shift/relay/level.c", "second-shift/relay/view.c", "second-shift/relay/carbine.c", "second-shift/shift.c" });
    const game = p.module(&.{"second-shift/station.c"});
    stationData(r, game, common);
    const gameplay = b.addLibrary(.{ .name = "gameplay", .root_module = common });
    game.addCSourceFiles(.{ .files = &.{ "second-shift/menu.c", "second-shift/network.c", "second-shift/backdrop.c", "second-shift/workshop.c", "second-shift/arsenal.c", "second-shift/sound.c", "second-shift/atmosphere.c", "second-shift/hands.c", "second-shift/handling.c", "second-shift/pursuit.c", "second-shift/freight.c", "second-shift/ragwing.c", "second-shift/fragments.c", "second-shift/burrlings/gibs.c" }, .flags = flags });
    for ([_][]const u8{ "courier", "frontier" }) |extra| {
        const file = b.fmt("second-shift/{s}.c", .{extra});
        if (present(b, file)) game.addCSourceFile(.{ .file = b.path(file), .flags = flags });
    }
    const station = b.addLibrary(.{ .name = "station", .root_module = game });
    const main = p.module(&.{"second-shift/main.c"});
    main.linkLibrary(station);
    main.linkLibrary(gameplay);
    const build_game = b.step(shift, "Build Rogue Shooter");
    const app = r.exe(build_game, shift, main);
    b.getInstallStep().dependOn(build_game);
    r.put(fw.path("assets/ui/FONT-LICENSE"), "assets/ui/FONT-LICENSE");
    r.put(b.path("second-shift/assets/audio/CREDITS.md"), "assets/audio/CREDITS.md");
    const package = b.addSystemCommand(&.{ "python3", "tools/package.py", r.path("") });
    package.step.dependOn(build_game);
    package.addDirectoryArg(fw.path("vendor"));
    package.addFileArg(fw.namedLazyPath("sdl-license"));
    package.addArg(app.out_filename);
    package.addArgs(r.manifest.items);
    b.step("package", "Create a standalone Rogue Shooter archive").dependOn(&package.step);
    _ = r.command(b.step("run", "Launch Rogue Shooter"), app, build_game, &.{}, false);
    const check = p.module(&.{"second-shift/check.c"});
    check.linkLibrary(station);
    check.linkLibrary(gameplay);
    const checks = b.step("checks", "Compile Rogue Shooter checks without launching");
    const test_app = r.exe(checks, "check", check);
    const physics = r.exe(checks, "physics-check", p.module(&.{ "second-shift/physics_check.c", "second-shift/fragments.c", "second-shift/burrlings/gibs.c" }));
    const tests = b.step("test", "Run Rogue Shooter tests offscreen");
    const effects_check = p.module(&.{"second-shift/effects_check.c"});
    effects_check.linkLibrary(station);
    effects_check.linkLibrary(gameplay);
    const effects_app = r.exe(checks, "effects-check", effects_check);
    const effects = b.step("test-effects", "Check spatial sounds, decals, volumes and map lifetimes offscreen");
    _ = r.command(effects, effects_app, checks, &.{}, true);
    tests.dependOn(effects);
    const phys = b.step("test-physics", "Run physics checks");
    _ = r.command(phys, physics, checks, &.{}, true);
    tests.dependOn(phys);
    const menu = b.step("test-menu", "Check title and menu navigation");
    _ = r.command(menu, test_app, checks, &.{"--menu"}, true);
    tests.dependOn(menu);
    const snapshot = b.step("test-network-snapshot", "Check complete offline network snapshots and the F11 panel");
    _ = r.command(snapshot, test_app, checks, &.{"--network-snapshot"}, true);

    const all = b.step("all", "Build Rogue Shooter, tools, studies and checks");
    all.dependOn(build_game);
    all.dependOn(checks);
    weaponKit(p, all);
    studies(r, gameplay, all);
    media(r, checks);
    luaArena(p);
    benchmarks(r, station, gameplay, single);
    const catalog_test = b.addSystemCommand(&.{ "python3", "test_entities.py", r.path("fieldwork.entities") });
    catalog_test.setCwd(b.path(shift));
    catalog_test.step.dependOn(r.data);
    b.step("test-entities", "Verify map entities").dependOn(&catalog_test.step);
    tests.dependOn(&catalog_test.step);
    const routes = b.step("test-routes", "Exercise the districts and game routes");
    const districts = b.step("test-districts", "Exercise each district");
    var previous = menu;
    for ([_][]const u8{ "saltworks", "kiln-row", "night-mail" }) |map| {
        const cmd = r.command(districts, test_app, checks, &.{ "--district", map }, true);
        cmd.step.dependOn(previous);
        previous = &cmd.step;
    }
    routes.dependOn(districts);
    for ([_][]const u8{ "freight", "grain", "ragwing", "shed", "weapons", "evolution", "frontier-run", "ai", "gibs", "lower", "upper", "services" }) |mode| {
        if (std.mem.eql(u8, mode, "evolution") and !present(b, "second-shift/courier.c")) continue;
        if (std.mem.eql(u8, mode, "frontier-run") and !present(b, "second-shift/frontier.c")) continue;
        const cmd = r.command(routes, test_app, checks, &.{b.fmt("--{s}", .{mode})}, true);
        cmd.step.dependOn(previous);
        previous = &cmd.step;
    }
    _ = r.command(tests, test_app, routes, &.{}, true);
}

fn weaponKit(p: Project, all: *Step) void {
    const b = p.b;
    const base = Runtime.init(p, kit);
    const ink = Runtime.init(p, "outpost");
    const weapon = p.module(&.{"weapon-kit/weapon.c"});
    const entities = p.entities(weapon, p.weapons, "weapons.inc");
    const shared = b.addLibrary(.{ .name = "weapons", .root_module = weapon });
    for ([_]Runtime{ base, ink }, [_]Style{ .stock, .ink }) |r, style| {
        shaders(r, style);
        r.put(entities, "fieldwork.entities");
        r.copy(b.path(kit ++ "/assets"), "assets", ".glb");
    }
    ink.copy(b.path(comic), "assets", ".glb");
    const tools = b.step(kit, "Build the weapon inspector and preview tools");
    const demo = b.step("comic", "Build the Outpost sample");
    const forge = b.step("forge", "Build the weapon workbench");
    for ([_]*Step{ tools, demo, forge }) |dep| all.dependOn(dep);
    const test_kit = b.step("test-weapon-kit", "Validate recipes and weapon behavior");
    const validate = b.addSystemCommand(&.{ "python3", "-B", "test_catalog.py" });
    validate.setCwd(b.path(kit));
    test_kit.dependOn(&validate.step);
    for ([_][]const u8{ "inspect", "check", "preview", "gpu_test", "outpost", "capture", "workbench", "forge-capture" }, 0..) |name, i| {
        const r = if (i < 4) base else ink;
        const ready = if (i < 4) tools else if (i < 6) demo else forge;
        const m = p.module(switch (i) {
            0 => &.{"weapon-kit/inspect.c"},
            1 => &.{"weapon-kit/test.c"},
            2 => &.{"weapon-kit/preview.c"},
            3 => &.{"weapon-kit/gpu_test.c"},
            4 => &.{ "weapon-kit/comic/main.c", "weapon-kit/comic/scene.c" },
            5 => &.{ "weapon-kit/comic/capture.c", "weapon-kit/comic/scene.c" },
            6 => &.{ "weapon-kit/forge/main.c", "weapon-kit/forge/forge.c", "weapon-kit/forge/panel.c" },
            else => &.{ "weapon-kit/forge/capture.c", "weapon-kit/forge/forge.c", "weapon-kit/forge/panel.c" },
        });
        m.linkLibrary(shared);
        const app = r.exe(ready, name, m);
        switch (i) {
            0 => {
                _ = r.command(test_kit, app, ready, &.{ "shotgun", "4", "4" }, true);
                _ = r.command(b.step("inspect", "List or inspect recipes"), app, ready, &.{}, false);
            },
            1 => _ = r.command(test_kit, app, ready, &.{}, true),
            2 => {
                _ = r.command(b.step("preview", "Preview a weapon recipe"), app, ready, &.{}, false);
                _ = r.command(b.step("test-preview", "Smoke test the weapon preview"), app, ready, &.{"--smoke"}, true);
            },
            3 => _ = r.command(b.step("test-weapon-gpu", "Test weapons on the GPU"), app, ready, &.{}, true),
            4 => _ = r.command(b.step("run-comic", "Launch Outpost"), app, ready, &.{}, false),
            5 => _ = r.command(b.step("test-comic", "Check Outpost"), app, ready, &.{}, true),
            6 => _ = r.command(b.step("run-forge", "Launch the workbench"), app, ready, &.{}, false),
            else => _ = r.command(b.step("test-forge", "Check the workbench"), app, ready, &.{}, true),
        }
    }
}

fn studies(r: Runtime, gameplay: *Compile, all: *Step) void {
    const p = r.p;
    const b = p.b;
    const step = b.step("studies", "Build the available creature studies");
    all.dependOn(step);
    for ([_][]const u8{ "burrlings", "underfoot", "yard-guard" }, 0..) |name, i| {
        const study = b.fmt("second-shift/{s}/study.c", .{name});
        if (!present(b, study)) continue;
        const m = p.module(&.{study});
        m.linkLibrary(gameplay);
        const assets = if (i == 1) Runtime.init(p, "underfoot") else r;
        switch (i) {
            0 => {
                m.addCMacro("GIB_STUDY", "1");
                m.addCSourceFile(.{ .file = b.path(shift ++ "/burrlings/gibs.c"), .flags = flags });
                for ([_][]const u8{ "contacts", "gib_shapes" }, [_][]const u8{ "eye_contacts.inc", "gib_shapes.inc" }) |script, file| {
                    const dir = b.path(shift ++ "/burrlings");
                    const gen = b.addSystemCommand(&.{"python3"});
                    gen.setCwd(dir);
                    gen.addFileArg(dir.path(b, b.fmt("{s}.py", .{script})));
                    for ([_][]const u8{ "assets", "assets/gibs" }) |folder| {
                        const root = dir.path(b, folder);
                        for (files.list(b, root, ".glb", &.{})) |src| gen.addFileInput(root.path(b, src));
                    }
                    const generated = gen.addOutputFileArg(file);
                    m.addIncludePath(generated.dirname());
                    if (std.mem.eql(u8, script, "gib_shapes")) {
                        const trace = p.module(&.{ "second-shift/burrlings/trace.c", "second-shift/burrlings/gibs.c" });
                        trace.addCMacro("GIB_STUDY", "1");
                        trace.addIncludePath(generated.dirname());
                        const tool = b.addExecutable(.{ .name = "gib-trace", .root_module = trace });
                        const bake = b.addSystemCommand(&.{ "python3", "gib_bake.py" });
                        bake.addFileArg(tool.getEmittedBin());
                        bake.setCwd(dir);
                        b.step("burrlings-bake", "Bake portable breakup animations").dependOn(&bake.step);
                    }
                }
            },
            1 => {
                shaders(assets, .closeup);
                const copy = b.addInstallDirectory(.{ .source_dir = b.path(shift ++ "/assets"), .install_dir = .bin, .install_subdir = "underfoot/assets" });
                assets.data.dependOn(&copy.step);
                assets.copy(b.path(kit ++ "/assets"), "assets", ".glb");
                assets.put(b.path(shift ++ "/underfoot/underfoot.glb"), "assets/underfoot.glb");
            },
            else => assets.copy(b.path(shift ++ "/yard-guard"), "assets", ".glb"),
        }
        const ready = b.step(name, b.fmt("Build the {s} study", .{name}));
        const app = assets.exe(ready, name, m);
        _ = assets.command(b.step(b.fmt("run-{s}", .{name}), b.fmt("Run the {s} study", .{name})), app, ready, &.{}, false);
        step.dependOn(ready);
    }
}

fn startupBench(r: Runtime, libs: []const *Compile, single: bool, ready: *Step, foundry: bool) void {
    const b = r.p.b;
    const m = r.p.module(&.{"tests/loading/benchmark.c"});
    m.addIncludePath(r.p.fw.namedLazyPath("vulkan-headers"));
    if (foundry) {
        m.addCMacro("FOUNDRY_BENCH", "1");
        m.addIncludePath(r.p.fw.path("src"));
        m.addIncludePath(r.p.fw.path("tests"));
    }
    // Zig's executable step does not expose --wrap. Resolve the three
    // instrumentation hooks with Zig's bundled LLD before the final link.
    const obj = b.addObject(.{ .name = "startup", .root_module = m });
    const wrap = b.addSystemCommand(&.{ b.graph.zig_exe, "ld.lld", "-r", "--wrap=SDL_CreateGPUDevice", "--wrap=asset_startup_wait", "--wrap=SDL_Vulkan_GetVkGetInstanceProcAddr_REAL" });
    wrap.addFileArg(obj.getEmittedBin());
    for (libs) |lib| wrap.addFileArg(lib.getEmittedBin());
    for ([_][]const u8{ "fieldwork", "SDL3" }) |name| wrap.addFileArg(r.p.fw.artifact(name).getEmittedBin());
    wrap.addArg("-o");
    const link = b.createModule(.{ .target = r.p.target, .optimize = r.p.optimize, .link_libcpp = true, .link_libc = true });
    link.addObjectFile(wrap.addOutputFileArg("startup.o"));
    const app = b.addExecutable(.{ .name = if (single) "startup-bench-single" else "startup-bench-stock", .root_module = link });
    ready.dependOn(&b.addInstallBinFile(app.getEmittedBin(), b.pathJoin(&.{ r.dir, app.out_filename })).step);
    ready.dependOn(r.data);
}

fn benchmarks(r: Runtime, station: *Compile, gameplay: *Compile, single: bool) void {
    if (r.p.target.result.os.tag != .linux) return;
    const b = r.p.b;
    const fw = r.p.fw;
    const ready = b.step("startup-bench", "Build available instrumented startup benchmarks on Linux");
    startupBench(r, &.{ station, gameplay }, single, ready, false);
    // Foundry belongs to the engine's optional legacy sample checkout.
    // Configuring a standalone game must also work with the current SDK layout.
    fw.builder.build_root.handle.access(b.graph.io, "shaders/game", .{}) catch return;
    const foundry = Runtime.init(r.p, "foundry");
    shaders(foundry, .stock);
    const root = fw.path("shaders/game");
    for (files.list(b, root, ".frag", &.{})) |file| {
        const run = b.addRunArtifact(fw.artifact("fieldwork-shader"));
        run.addFileArg(root.path(b, file));
        for (files.list(b, root, ".glsl", &.{})) |inc| run.addFileInput(root.path(b, inc));
        const out = b.fmt("{s}.spv", .{file});
        foundry.put(run.addOutputFileArg(out), b.pathJoin(&.{ "shaders/game", out }));
    }
    foundry.data.dependOn(&b.addInstallDirectory(.{ .source_dir = fw.path("assets"), .install_dir = .bin, .install_subdir = "foundry/assets" }).step);
    startupBench(foundry, &.{fw.artifact("rooms")}, single, ready, true);
}

fn luaArena(p: Project) void {
    const b = p.b;
    if (!present(b, "lua-arena/host.c")) return;
    const r = Runtime.init(p, "lua-arena");
    shaders(r, .stock);
    r.copy(b.path("lua-arena"), "", ".lua");
    r.put(b.path("lua-arena/bench/stress.lua"), "bench/stress.lua");
    const arena = b.step("lua-arena", "Build the Lua and native arena examples");
    const bench = b.step("lua-bench", "Build the arena comparison programs");
    const timed = b.addSystemCommand(&.{ "python3", "bench/run.py", "--bin", r.path("") });
    timed.setCwd(b.path("lua-arena"));
    timed.setEnvironmentVariable("FW_TEST_OFFSCREEN", "1");
    timed.setEnvironmentVariable("SDL_AUDIO_DRIVER", "dummy");
    timed.setEnvironmentVariable("DHOP", "0");
    timed.step.dependOn(bench);
    if (b.args) |args| timed.addArgs(args);
    b.step("bench-lua", "Run paired headless Lua and C benchmarks").dependOn(&timed.step);
    for ([_][]const u8{ "host", "arena-c", "lua", "c" }, 0..) |name, i| {
        const m = p.module(&.{if (i == 0) "lua-arena/host.c" else if (i == 1) "lua-arena/arena.c" else "lua-arena/bench/driver.c"});
        if (i % 2 == 0) m.linkSystemLibrary("lua5.2", .{ .use_pkg_config = .force });
        if (i == 2) m.addCMacro("BENCH_LUA", "1");
        const app = r.exe(if (i < 2) arena else bench, name, m);
        if (i < 2) {
            const target = if (i == 0) "lua" else "arena-c";
            _ = r.command(b.step(b.fmt("run-{s}", .{target}), "Play arena"), app, arena, &.{"--play"}, false);
            _ = r.command(b.step(b.fmt("test-{s}", .{target}), "Smoke check arena"), app, arena, &.{"--smoke"}, true);
        }
        if (i == 0) _ = r.command(b.step("test-lua-script", "Verify Lua game rules"), app, arena, &.{"--check"}, true);
    }
}

fn media(r: Runtime, checks: *Step) void {
    const b = r.p.b;
    const art = [_][]const u8{ "art", "station", "shed", "freight", "gloves", "ragwing", "sounds", "districts", "courier", "courier-study", "frontier", "frontier-study", "frontier-studio", "comic-art", "export", "burrlings-art", "burrlings-export", "burrlings-tissue", "underfoot-art", "yard-guard-art" };
    const game_captures = [_][]const u8{ "capture", "postcards", "district-tour", "impacts", "colliders", "showcase", "flight", "freight-preview", "courier-preview", "frontier-preview", "compound" };
    const kit_captures = [_][]const u8{ "reel", "comic-reel", "lever-reel", "forge-reel", "astral-reel", "storybook-reel" };
    const study_captures = [_][]const u8{ "burrlings-movie", "burrlings-effects", "underfoot-movie", "yard-guard-movie" };
    const captures = game_captures ++ kit_captures ++ study_captures;
    const verify = b.step("burrlings-verify", "Check Burrling meshes, poses and debris simulation");
    verify.dependOn(&b.top_level_steps.get("burrlings-bake").?.step);
    verify.dependOn(&b.top_level_steps.get("burrlings").?.step);
    for (art ++ captures, 0..) |name, i| {
        if (std.mem.startsWith(u8, name, "courier") and !present(b, "second-shift/art/courier.py")) continue;
        if (std.mem.startsWith(u8, name, "frontier") and !present(b, "second-shift/art/frontier.py")) continue;
        if (std.mem.startsWith(u8, name, "underfoot") and !present(b, "second-shift/underfoot/study.c")) continue;
        if (std.mem.startsWith(u8, name, "yard-guard") and !present(b, "second-shift/yard-guard/study.c")) continue;
        const cmd = b.addSystemCommand(&.{ "python3", "tools/media.py", name, b.getInstallPath(.bin, "") });
        if (b.args) |args| cmd.addArgs(args);
        cmd.setEnvironmentVariable("FW_TEST_OFFSCREEN", "1");
        cmd.setEnvironmentVariable("SDL_AUDIO_DRIVER", "dummy");
        cmd.setEnvironmentVariable("DHOP", "0");
        if (i >= art.len) {
            const capture = i - art.len;
            if (capture < game_captures.len) cmd.step.dependOn(checks) else if (capture < game_captures.len + kit_captures.len) {
                for ([_][]const u8{ kit, "comic", "forge" }) |tool| cmd.step.dependOn(&b.top_level_steps.get(tool).?.step);
            } else cmd.step.dependOn(&b.top_level_steps.get("studies").?.step);
        }
        b.step(name, b.fmt("Run the {s} asset workflow", .{name})).dependOn(&cmd.step);
    }
}
