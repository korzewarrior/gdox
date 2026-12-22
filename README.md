# GDOX

Play original Xbox, Xbox 360, GameCube, and Wii discs directly from standard
optical drives. No firmware flashing.

[Download](https://signalspike.games/tools/gdox/#downloads) /
[Drives](https://signalspike.games/tools/gdox/#drives) /
[Drive Reporter](https://signalspike.games/tools/gdox/#diagnostics) /
[User Guide](docs/USER_GUIDE.md) /
[Discord](https://discord.signalspike.games)

![GDOX Play tab with an Original Xbox disc ready in xemu](docs/screenshots/play-xbox.webp)

| | |
| --- | --- |
| ![Xbox 360 disc in GDOX](docs/screenshots/play-x360.webp) | ![GameCube disc in GDOX](docs/screenshots/play-gamecube.webp) |
| ![Wii disc in GDOX](docs/screenshots/play-wii.webp) | ![Live drive telemetry in GDOX Details](docs/screenshots/details.webp) |

## How it works

Put a retail disc into a supported USB or SATA optical drive and press Play.
GDOX streams directly to bundled xemu, Xenia, or Dolphin using temporary memory
state and restores your drive on close or eject.

Saves stay in your user folder while disc data stays temporary. Owned Original
Xbox discs can also be backed up as verified XISOs or full images.

## Add your drive

If your drive is not supported yet, open **Details** and click **Copy drive
report** (or run `gdox --diag`), then share it on
[Discord](https://discord.signalspike.games) or a GitHub issue.

For a live test with a GDOX developer, download the standalone
[Drive Reporter](https://signalspike.games/tools/gdox/#diagnostics) for
Windows, Linux, or Steam Deck. Read the
[testing instructions](docs/USER_GUIDE.md#drive-diagnostics) before connecting.

## Building

```sh
make check
```

See [DEVELOPMENT.md](docs/DEVELOPMENT.md) for toolchain dependencies.

[Contributing](CONTRIBUTING.md) /
[Architecture](docs/ARCHITECTURE.md) /
[Status](docs/STATUS.md) /
[Safety](docs/SAFETY.md) /
[License](LICENSE)
