# Fieldwork tests

When testing the sibling Fieldwork engine from RogueShooter, follow
[`../Fieldwork/AGENTS.md`](../Fieldwork/AGENTS.md) and run its quiet runner
from the engine checkout. Prefer focused tests and targeted sanitizer checks.
Reserve complete sanitizer runs for broad engine changes or overnight testing.

Use worker physics. Only compare against single-threaded physics after a
multithreading issue appears. Run arcade games only when explicitly requested.
Run network checks only when the work changes network files.

Keep automated tests and frame captures off the desktop. Use the quiet
runner for Fieldwork and set `FW_TEST_OFFSCREEN=1` for standalone scripted
runs with the current SDK. Only launch a visible preview, game or presentation
benchmark when the user explicitly asks for it. If offscreen startup fails,
report the failure without retrying on the desktop.
