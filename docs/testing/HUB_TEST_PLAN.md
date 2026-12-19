# Hub tests

Run tests/ecosystem/test_editor.py using the [setup](../ecosystem/MASTER_ECOSYSTEM.md).
The Hub test switches red and green, reopens the registry, searches for a project
and checks that video paths stay separate. Frozen --self-test verifies discovery.

For Windows process checks, run tests/ecosystem/check_processes.py with the
absolute Studio and Pattimage executable paths. It launches temporary projects
with offscreen Qt and isolated settings and stops only its own test processes.
The test starts Studio in the editor role to avoid leaving a child process when
the crash-monitor parent stops. Normal Hub launches retain the parent.
Passed 2026-12-15 with a source Hub, installed Studio and packaged Pattimage.
Also verify visible focus, scaling, search, pin, hide and missing-app messages manually.
