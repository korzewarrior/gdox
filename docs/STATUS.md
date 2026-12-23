# status

this page records physical validation and exact drive support.

## Wii validation

The GP63EX70 RF02 Linux reader accepts single-layer Wii discs. Twilight Princess
(`RZDE01`, revision 2) reads through the final sector, boots, creates a save,
and reaches the new-game opening through the GDOX disc bridge. Automated
input uses an emulated Wii Remote and Nunchuk. See [Wii playback](wii-live.md)
for current limits.

## current systems

original Xbox, Xbox 360, and Linux GameCube and single-layer Wii direct-disc
playback are supported. the exact Xbox 360 platform, drive, and media matrix
is maintained in `XBOX360.md`.

## host platforms

| platform | original Xbox current state |
|---|---|
| linux x86-64 | live play validated on arch linux |
| steam deck | live play validated in gaming mode |
| macos apple silicon | live play validated |
| macos intel | image playback |
| windows 11 x86-64 | live path validated with the stock driver |
| android arm64 | physical playback reaches the game menu on android 16; not released |

for Original Xbox, the desktop app can play from a disc or preserved image and
make a playable xiso or full-disc image. Firmware, EEPROM, and settings live
outside the application folder. The 0.2 implementation keeps the complete guest
HDD volatile and permits only its fixed configuration/profile area, logical
E:\UDATA, and positively reviewed E:\TDATA save paths to cross that boundary.
Game contents and emulator scratch are not persistent. Xbox 360 preservation
is disabled.

the desktop implementation has fail-closed migration orchestration for the fixed
historical GDOX-managed xemu HDD: source attestation, no-boot read-only
projection, independent vault validation, and exact unchanged-source deletion.
the desktop package gates cover repeat launch, save projection, migration,
recovery, and process teardown. android remains blocked until its packaged
runtime and managed-storage transition pass the equivalent save-boundary tests.

## drive profiles

The physical adapters recognize nine exact profiles. GP63EX70 RF01, SP80,
GP57EB40, HP AD-7701H and the native SATA ASUS DRW-24D5MT remain experimental.

| identity | current validation |
|---|---|
| `HL-DT-ST DVDRAM GP63EX70 RF02`, USB `0e8d:1887` | live play validated |
| `HL-DT-ST DVDRAM GP63EX70 RF01`, USB `0e8d:1887` | Call of Duty: Finest Hour (XGD1) played in xemu through the Windows diagnostic connection. Activation and restoration verified. See [RF01 evidence](GP63_RF01.md). |
| `HL-DT-ST DVDRAM GP65NB60 PB00`, USB `0e8d:1887` | live play and restoration validated on windows 11 with the stock driver |
| `HL-DT-ST DVDRAM SP80NB80 RF02`, USB `0e8d:1887` | exact identity and GP63-layout XGD1 stock registers confirmed remotely on Ubuntu; live activation, play, and restoration remain to be physically validated; see `SP80_RF02.md` |
| `HL-DT-ST DVDRAM GP08NU10 JE01`, Prolific PL-2507 USB `152e:2507` | find, volatile activation, and xbox-sector read confirmed externally |
| `ASUS SDRW-08D1S-U A202`, Initio USB `13fd:1640` | original Xbox live play and restoration validated on windows 11 with the stock driver |
| `ASUS DRW-24D5MT 2.00`, native SATA on Windows | XGD2 Wave 2 activation, game-sector reads, and restoration validated through the diagnostic transport; Assassin's Creed playback reported by Hexode on Windows; see `ASUS_MT1862.md` |
| `HL-DT-ST DVDRAM GP57EB40 PB00`, USB `0e8d:1887` | XGD2 Wave 2 activation, game-sector reads, and restoration verified through diagnostics on Windows; USB discovery enabled cross-platform; gameplay pending; see `GP57EB40_PB00.md` |
| `hp DVD RW AD-7701H 2.85`, USB `13fd:0840` | XGD1 directory, complete executable, 64 KiB reads across both layers and restoration verified through diagnostics on Windows; USB discovery enabled cross-platform; Unreal Championship launch reported; see `AD7701H.md` |

similar retail names, firmware revisions, bridges, and internal mechanisms are
not implied compatible. `GP65NB60 PB01` is not supported. other drives need
separate adapters.

Xbox 360 physical validation is narrower:

| identity | media | current validation |
|---|---|---|
| `HL-DT-ST DVDRAM GP63EX70 RF02`, USB `0e8d:1887` | XGD2 Wave 1, XGD2 Wave 2, and XGD3 | controllable gameplay validated on the host combinations in `XBOX360.md` |
| `ASUS SDRW-08D1S-U A202`, Initio USB `13fd:1640` | XGD2 | reader, sustained stream, rendered startup, and restoration validated on Linux through Proton; stable tested-title execution not established |
| `ASUS DRW-24D5MT 2.00`, native SATA on Windows | XGD2 Wave 2 only | experimental reader and restoration validated remotely; Assassin's Creed playback reported by Hexode on Windows |
| `HL-DT-ST DVDRAM GP57EB40 PB00`, USB `0e8d:1887` | XGD2 Wave 2 only | experimental reader and restoration verified remotely on Windows; gameplay pending |

## GameCube validation

The Linux GP63EX70 RF02 reader has been tested with X-Men Legends (`GXLE52`)
using the bundled Dolphin 2609a build. The integrated application boots the
physical disc, completes the story intro, accepts automated gameplay input,
and restores the drive on normal shutdown. A terminated stream helper is
reported and can be shut down without retaining a mount or emulator process.
Vulkan playback remained active for over 23 minutes. A final 5,000-frame sample
had no frame longer than 100 ms; the performance overlay also confirmed full
emulation speed. Optical seeks still produced occasional loading stalls, so
this is not a guarantee of stall-free playback for every scene or disc.

This release does not claim full-game completion, universal DVD-drive support,
remote-drive playback, or GameCube support on Windows or macOS.
The Linux runtime is included on Steam Deck; GameCube hardware validation on
the Deck remains pending. Physical controller validation for this packaged
build remains pending; controller configuration is available in Dolphin.
See `gamecube-live.md` for the complete reader and storage contract.

## preservation

a full-size image is not automatically redump-complete. gdox reports hashes,
unreadable sectors, and available security evidence separately. the stock
gp63 cannot create signed challenge data the drive did not return.
