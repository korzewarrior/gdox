# GDOX

Play console games straight from the disc on your computer. No firmware flashing.

[Download](https://signalspike.games/tools/gdox/#downloads) /
[Drive not working?](#help-us-add-your-drive) /
[Compatibility](docs/STATUS.md) /
[Drive Reporter](https://signalspike.games/tools/gdox/#diagnostics) /
[User Guide](docs/USER_GUIDE.md) /
[Discord](https://discord.signalspike.games)

![GDOX Play tab with an Original Xbox disc ready in xemu](docs/screenshots/play-xbox.webp)

| | |
| --- | --- |
| ![Xbox 360 disc in GDOX](docs/screenshots/play-x360.webp) | ![GameCube disc in GDOX](docs/screenshots/play-gamecube.webp) |
| ![Wii disc in GDOX](docs/screenshots/play-wii.webp) | ![Live drive telemetry in GDOX Details](docs/screenshots/details.webp) |

## How it works

Insert a game disc in your optical drive and press **Play**. GDOX opens the
right emulator and reads the game directly from the disc.

Your saves stay in your user folder across updates.

## Help us add your drive

We’re working toward support for every drive. If a disc won’t play, open
**Details → Copy drive report** or run `gdox --diag`. Paste the report on
[Discord](https://discord.signalspike.games) or in a
[GitHub issue](https://github.com/korzewarrior/gdox/issues/new)
with the game title and what happened.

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
