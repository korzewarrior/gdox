# Contributing

Adding support for more optical drives is the main priority.

## Reporting a drive

Open **Details** in GDOX and click **Copy drive report** (or run `gdox --diag`),
then share the report, game title and what happened on
[Discord](https://discord.signalspike.games) or in a
[GitHub issue](https://github.com/korzewarrior/gdox/issues/new).
If we need a live test, we’ll invite you to an optional
[Drive Reporter session](docs/USER_GUIDE.md#live-testing-with-drive-reporter).

## Drive adapters

Each drive adapter requires exact USB/SCSI identity checks, volatile state
verification and restoration, and physical test results. Never loosen an
existing identity check or send unknown vendor commands to untested hardware.

Keep model numbers, firmware revisions and disc formats in
[the compatibility notes](docs/STATUS.md). Summarize drive support changes
briefly in release notes and link to [drive reporting](https://signalspike.games/tools/gdox/#drives).

## Code changes

Keep platform code out of `src/core/` and hardware access out of `src/ui/` (see
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)). Run `make check` before opening
a pull request.

Do not commit firmware images, keys, game dumps, serial numbers, or local
paths. Contributions use the repository's CC0 dedication.
