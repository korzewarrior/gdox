# Contributing

Adding support for more optical drives is the main priority.

## Reporting a drive

Open **Details** in GDOX and click **Copy drive report** (or run `gdox --diag`),
then share the JSON and a photo of the drive label on
[Discord](https://discord.signalspike.games) or in a GitHub issue. If a
developer requests a live test, see the
[Drive Reporter downloads](https://signalspike.games/tools/gdox/#diagnostics)
and [testing instructions](docs/USER_GUIDE.md#drive-diagnostics).

## Drive adapters

Each drive adapter requires exact USB/SCSI identity checks, volatile state
verification and restoration, and physical test results. Never loosen an
existing identity check or send unknown vendor commands to untested hardware.

## Code changes

Keep platform code out of `src/core/` and hardware access out of `src/ui/` (see
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)). Run `make check` before opening
a pull request.

Do not commit firmware images, keys, game dumps, serial numbers, or local
paths. Contributions use the repository's CC0 dedication.
