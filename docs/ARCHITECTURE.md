# OVERWATCH architecture

## Components

    Desktop (C++20/Qt 6) --REST+TLS--> Core (Go) <--gRPC+TLS-- Agent (Rust/Tokio)
                         <--events----      |
                                    PostgreSQL or SQLite

- Agents dial out to the Core, so monitored devices need no inbound ports.
- The desktop never talks to agents directly.
- Dashboard updates: the Core will push events over server-sent events (planned).
- Standalone mode: Core and SQLite on the administrator's machine.

## Status model

Connection state and review state are stored separately.

- `ONLINE` / `OFFLINE` comes from heartbeats. Offline means "not reachable", not "powered off".
- A device with unacknowledged changes is shown as `CHANGED` (red), whether or not it is connected.
  The card still shows the connection state as text.
- Acknowledging a change never rewrites the baseline. Baseline updates are a separate, authorised action.

## Security design (planned, not yet implemented)

- Pairing: single-use, short-lived code, then a per-device client certificate (mTLS).
  The Core takes device identity from the certificate, never from message fields.
- Fingerprints are a change signal, not proof of identity.
- Passwords: Argon2id. Sessions expire. Every admin action is audited.
- File monitoring: metadata only, only in explicitly approved directories.

## Directory structure

    overwatch/
      desktop/   native dashboard (domain/, src/, qml/, tests/)
      core/      Go server
      agent/     Rust agent
      proto/     agent protocol
      db/        migrations
      docs/

Planned later: `packaging/` (Phase 14), `enterprise/` (Phase 13, separate licence;
Community code must never import it).

## Dependencies

| Part | Needed now | Added later |
|---|---|---|
| Desktop | CMake 3.21+, C++20 compiler, Qt 6.5+ (Core, Gui, Qml, Quick, QuickControls2) | Qt Network |
| Core | Go 1.22+ | grpc-go, protobuf, pgx, SQLite driver, argon2 |
| Agent | Rust stable | tokio, tonic, rustls, sysinfo |
| Tooling | | protoc |

## Platform limitations

- Windows: hardware data comes from WMI/Win32. Serial numbers can be blank or generic.
- Linux: SMBIOS serials usually need root. Display details differ between X11 and Wayland.
- macOS: file access needs user-granted privacy permissions. Signing and notarisation need
  an Apple developer account and a Mac.
- SSD/HDD detection is unreliable behind some USB bridges, RAID controllers and VMs. Report "unknown".
- A dead network and a powered-off machine look the same to the Core.
- Desktop and agent packages must be built and tested on each target OS.

## Scale

No capacity figure is claimed until load tests exist. SQLite is meant for small local installs;
PostgreSQL for central ones. Device lists will need server-side pagination.

## Development sequence

1 foundation, 2 dashboard, 3 core+database, 4 pairing+auth, 5 Windows agent, 6 live status,
7 inventory, 8 baselines, 9 profiles+files, 10 alerts, 11 remote maintenance,
12 Linux/macOS agents, 13 enterprise, 14 testing+packaging.
Tests are written with each phase; phase 14 adds end-to-end and release checks.
