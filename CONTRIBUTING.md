# Contributing

GDOX supports original Xbox, Xbox 360, GameCube, and Wii direct-disc playback.
Adding more exact optical-drive profiles is the main priority.

## Reporting a new drive

Open **Details** in GDOX and click **Copy drive report** (or run `gdox --diag`),
then post the JSON output along with a clear photo of the drive label on
[Discord](https://discord.signalspike.games) or in a GitHub issue. If we want to
investigate the drive live, we can schedule a short opt-in remote testing
session with a one-time invite code. Reach out before ordering or shipping any
hardware.

## Drive adapters

Every new drive gets its own adapter, exact USB/SCSI identity check, volatile
state verification and restoration path, and physical test results. Never loosen
an existing drive identity check or send unknown vendor RAM commands to untested
hardware.

## Everything else

Keep platform code out of `src/core/` and hardware access out of `src/ui/`. See
[architecture](docs/ARCHITECTURE.md) for the module boundaries enforced by
`scripts/audit_architecture.py`.

Run the full check before sending a patch:

```sh
make check
```

Do not commit firmware images, keys, game dumps, private logs, drive serials, or
local paths. Contributions use the repository's CC0 dedication.
