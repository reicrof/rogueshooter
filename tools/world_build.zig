// SDK build helper. Independent build.zig files can vendor this file verbatim.
const std = @import("std");
const Build = std.Build;
const Path = Build.LazyPath;

pub fn translate(b: *Build, header: Path, target: Build.ResolvedTarget, optimize: std.builtin.OptimizeMode) *Build.Step.TranslateC {
    const t = b.addTranslateC(.{ .root_source_file = header, .target = target, .optimize = optimize });
    if (optimize == .ReleaseFast or optimize == .ReleaseSmall) t.defineCMacro("NDEBUG", "1");
    return t;
}

pub fn generator(b: *Build, source: Path, t: *Build.Step.TranslateC) *Build.Module {
    const host = b.createModule(.{ .root_source_file = source, .target = b.graph.host, .optimize = .ReleaseSmall, .link_libc = true });
    host.addImport("entities", b.createModule(.{ .root_source_file = t.getOutput() }));
    return host;
}

pub const Output = struct { include: Path, report: Path };

// Include the declarations before fieldwork_effects.h in one C translation unit.
pub fn effects(b: *Build, tools: Path, t: *Build.Step.TranslateC) Build.LazyPath {
    const m = generator(b, tools.path(b, "zig/effects_generate.zig"), t);
    const scan = b.addRunArtifact(b.addExecutable(.{ .name = "fieldwork-effects", .root_module = m }));
    const files = b.addWriteFiles();
    return files.addCopyFile(scan.captureStdOut(.{}), "fieldwork_effects.h").dirname();
}

pub fn generate(b: *Build, tools: Path, t: *Build.Step.TranslateC, root: []const u8) Output {
    const m = generator(b, tools.path(b, "zig/world_generate.zig"), t);
    const opts = b.addOptions();
    opts.addOption([]const u8, "root", root);
    m.addOptions("options", opts);
    const scan = b.addRunArtifact(b.addExecutable(.{ .name = "fieldwork-world", .root_module = m }));
    const generate_c = b.addSystemCommand(&.{ "python3", "-B" });
    generate_c.addFileArg(tools.path(b, "world_codegen.py"));
    generate_c.addFileArg(scan.captureStdOut(.{}));
    const header = generate_c.addOutputFileArg("fieldwork_world.h");
    return .{ .include = header.dirname(), .report = generate_c.addOutputFileArg("world.schema") };
}

// Canonical field writers usable by game modules without linking the engine.
// Multiple comma-separated root typedefs produce one writer per record type.
pub fn snapshots(b: *Build, tools: Path, t: *Build.Step.TranslateC, roots: []const u8) Path {
    const m = generator(b, tools.path(b, "zig/world_generate.zig"), t);
    const opts = b.addOptions();
    opts.addOption([]const u8, "root", roots);
    m.addOptions("options", opts);
    const scan = b.addRunArtifact(b.addExecutable(.{ .name = "fieldwork-snapshots", .root_module = m }));
    const emit = b.addSystemCommand(&.{ "python3", "-B" });
    emit.addFileArg(tools.path(b, "snapshot_codegen.py"));
    emit.addFileArg(scan.captureStdOut(.{}));
    return emit.addOutputFileArg("fieldwork_snapshots.h").dirname();
}
