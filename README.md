# OVERWATCH

One platform. Every device. Complete visibility.

Early foundation (Phase 1 and a first cut of Phase 2). **It does not monitor any device yet.**

## Build

Desktop (Qt 6.5+):

    cmake -S desktop -B build/desktop -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/<compiler>
    cmake --build build/desktop --config Release
    ./build/desktop/overwatch --demo

On Windows the executable is `build\desktop\Release\overwatch.exe` (Visual Studio generator).
On macOS run `open build/desktop/overwatch.app --args --demo`.

Domain tests without Qt:

    cmake -S desktop -B build/domain -DOVERWATCH_BUILD_GUI=OFF
    cmake --build build/domain
    ctest --test-dir build/domain --output-on-failure

Core and agent:

    cd core && go test ./... && OVERWATCH_ADMIN_TOKEN=$(openssl rand -hex 32) go run .
    cd agent && cargo test && cargo run

## Status

| Area | State |
|---|---|
| Domain rules (status, filter, acknowledge) | Implemented, tested |
| Qt dashboard | Written, not yet compiled; demo data only |
| SQLite schema | Initial migration |
| PostgreSQL migration, migration runner | Not started |
| Agent protocol | Draft `.proto`, not yet generated |
| Core | Pairing, heartbeats, offline detection, change detection, ack, revoke. In memory only, plain HTTP on loopback, single admin token; tested |
| Agent | Prints version only |
| User accounts and roles, TLS, agent-side pairing and monitoring, alerts delivery, remote sessions, installers | Not started |

Also missing in the dashboard: creating workspaces, change classification, baseline approval,
notifications, saved settings, pagination.

Licence: Apache-2.0 for community components (see LICENSE).
