// The relay study uses Fieldwork's static transport, TLS and SDL libraries.
const std = @import("std");
const Build = std.Build;
const folder = "tests/network/arena";

pub fn add(b: *Build, fw: *Build.Dependency, target: Build.ResolvedTarget, optimize: std.builtin.OptimizeMode) void {
    const games = b.step("relay", "Build the relay and precision tools");
    const reconnect = b.addSystemCommand(&.{ "python3", folder ++ "/compare.py", b.getInstallPath(.bin, "relay/relay"), "--cases", "outage", "--port", "24134" });
    reconnect.step.dependOn(games);
    reconnect.setEnvironmentVariable("FW_TEST_OFFSCREEN", "1");
    b.step("test-relay-reconnect", "Check relay reconnect over loopback").dependOn(&reconnect.step);
    const network = b.step("test-relay-network", "Run relay loopback comparisons");
    var previous = games;
    for ([_][]const []const u8{
        &.{ "--port", "24120", "--props", "24", "256", "--lz4-report", "--motion-report" },
        &.{ "--port", "24121", "--props", "256", "--raw-poses" },
        &.{ "--port", "24131", "--props", "256", "--round-robin" },
        &.{ "--port", "24132", "--props", "256", "--fixed-radius", "--no-prediction" },
    }) |args| {
        const cmd = b.addSystemCommand(&.{ "python3", folder ++ "/play.py", "--mode", "bench", "--loopback", "--seconds", "5" });
        cmd.addArgs(args);
        cmd.setEnvironmentVariable("FW_TEST_OFFSCREEN", "1");
        cmd.setEnvironmentVariable("RELAY_BIN", b.getInstallPath(.bin, "relay"));
        cmd.step.dependOn(previous);
        previous = &cmd.step;
    }
    network.dependOn(previous);
    const tests = b.step("test-arena", "Run the relay unit and server tests");
    const benches = b.step("relay-bench", "Build relay simulation and rendering benchmarks");
    for ([_][]const u8{ "relay", "precision", "unit", "server_tests", "stress", "render_stress" }, 0..) |name, i| {
        const m = b.createModule(.{ .target = target, .optimize = optimize, .link_libcpp = true, .link_libc = true, .sanitize_c = .off });
        const cpp = &.{ "-std=c++17", "-ffp-contract=off" };
        const src = b.path(folder);
        m.addIncludePath(fw.path("vendor/qu3e/src"));
        m.addIncludePath(fw.path("vendor/dhop"));
        m.addCSourceFile(.{ .file = src.path(b, if (i == 0) "main.cpp" else b.fmt("{s}.cpp", .{name})), .flags = cpp });
        if (i != 1) m.addCSourceFile(.{ .file = src.path(b, "props.cpp"), .flags = cpp });
        if (i == 0 or i == 2 or i == 5) {
            m.addCSourceFiles(.{ .root = src, .files = &.{ "bridge.c", "lz4_report.c" }, .flags = &.{"-std=c11"} });
            m.linkLibrary(fw.artifact("fieldwork_net"));
            m.linkLibrary(fw.artifact("fieldwork_tls"));
        }
        m.linkLibrary(fw.artifact("fieldwork"));
        if (i == 0 or i == 5) {
            m.addIncludePath(fw.namedLazyPath("sdl-headers"));
            m.linkLibrary(fw.artifact("SDL3"));
            switch (target.result.os.tag) {
                .macos => {
                    m.addCMacro("GL_SILENCE_DEPRECATION", "1");
                    m.linkFramework("OpenGL", .{});
                },
                .windows => m.linkSystemLibrary("opengl32", .{}),
                else => m.linkSystemLibrary("GL", .{}),
            }
        }
        const app = b.addExecutable(.{ .name = name, .root_module = m });
        const install = b.addInstallBinFile(app.getEmittedBin(), b.pathJoin(&.{ "relay", app.out_filename }));
        if (i < 2) games.dependOn(&install.step) else if (i >= 4) benches.dependOn(&install.step) else {
            const cmd = b.addRunArtifact(app);
            cmd.setEnvironmentVariable("FW_TEST_OFFSCREEN", "1");
            cmd.setEnvironmentVariable("SDL_AUDIO_DRIVER", "dummy");
            tests.dependOn(&cmd.step);
        }
    }
}
