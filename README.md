# GDOX

GDOX plays original Xbox, Xbox 360, GameCube, and Wii discs straight from
off-the-shelf optical drives with no firmware flashing. It can also play owned
Xbox and Xbox 360 disc images and create playable XISOs or full-disc
preservation images from original Xbox discs.

[Download](https://signalspike.games/tools/gdox/#downloads) /
[Supported drives](https://signalspike.games/tools/gdox/#drives) /
[User guide](docs/USER_GUIDE.md) /
[Discord](https://discord.signalspike.games)

## Platform support

| Platform | Original Xbox | Xbox 360 | GameCube / Wii |
| --- | --- | --- | --- |
| Windows 11 x86-64 | Discs, images, preservation | Discs and images | - |
| Linux x86-64 | Discs, images, preservation | Discs and images | GP63EX70 RF02 discs |
| Steam Deck | Discs, images, preservation | Discs and images | Hardware validation pending |
| macOS Apple Silicon | Discs, images, preservation | - | - |
| macOS Intel | Images | - | - |
| Android arm64 | In development | - | - |

GDOX currently recognizes eight exact optical-drive profiles across MediaTek,
Prolific, and Initio USB bridges plus the native SATA ASUS DRW-24D5MT. Similar
model names, firmware revisions, and USB bridges are not interchangeable. See
[status](docs/STATUS.md) and [Xbox 360 support](docs/XBOX360.md) for per-drive
validation details.

Use **Drive** on Play or Preserve to pick a connected drive, or leave it on
**Automatic** to prefer a drive with a disc inserted.

Game data streams directly from the disc or image while the emulator runs. Saves
and profiles persist; game data and emulator scratch stay temporary. Dolphin
keeps its settings, saves, and shader caches. See
[GameCube playback](docs/gamecube-live.md) and
[Wii playback](docs/wii-live.md) for reader notes (Wii is currently single-layer
only).

## Need drive support?

If your optical drive is not supported yet, open **Details** and click
**Copy drive report** (or run `gdox --diag`), then share the JSON report on
[Discord](https://discord.signalspike.games) or a GitHub issue. The report
includes only drive model, connection type, and readiness with no serials,
paths, or host info. For new drive interfaces, we also run opt-in invite-code
remote testing sessions documented at
[signalspike.games/tools/gdox/#diagnostics](https://signalspike.games/tools/gdox/#diagnostics).

[Contributing](CONTRIBUTING.md) /
[Architecture](docs/ARCHITECTURE.md) /
[Status](docs/STATUS.md) /
[Safety](docs/SAFETY.md) /
[License](LICENSE)
