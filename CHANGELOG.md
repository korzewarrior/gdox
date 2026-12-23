# changes

## 0.4.1

- Add experimental original Xbox disc playback for the LG GP63EX70 with RF01 firmware and USB ID `0e8d:1887`. Check **Details** for the firmware revision and close the tray by hand.
- Verify the disc layout and drive settings before playback, then restore the original settings on close. RF01 accepts original Xbox discs (XGD1) only. RF02 support is unchanged.
- Verify *Call of Duty: Finest Hour* through the Windows Drive Reporter and local xemu. The final test reached the first mission, confirmed movement and pause controls, and completed all 9,238 emulator reads. [Test details and limits](https://github.com/korzewarrior/gdox/blob/v0.4.1/docs/GP63_RF01.md)

## 0.4.0

- refresh the desktop interface with a Windows 7 Aero theme, custom translucent window frame on Windows and X11, 3D console game cases with cover art, and a classic dark theme option
- add privacy-safe JSON drive reports from Details (`Copy drive report` / `gdox --diag`) and opt-in invite-code remote drive testing
- harden the remote testing relay with invite-gated sessions, per-IP rate limits, and clean session teardown
- move project links, release mirrors, and testing relay defaults to `signalspike.games/tools/gdox`

## 0.3.4

- retain file read-ahead when a request crosses a cached window boundary
- reduce drive commands by one third in the measured sequential music workload; this does not establish a gameplay frame-rate improvement

## 0.3.3

- double HP AD-7701H read batches and file read-ahead to 64 KiB, within the tested Windows transfer limit
- improve measured game-sector throughput from about 0.75 to 1.25 MiB/s on the tested drive; gameplay frame-rate improvement remains unmeasured

## 0.3.2

- add an experimental Windows reader for HP DVD RW AD-7701H 2.85 with USB bridge `13fd:0840`
- verify the complete firmware image before temporary geometry changes and retain cleanup ownership until restoration succeeds
- validate original Xbox directory, complete executable and both-layer reads through diagnostics; native discovery and gameplay remain pending

## 0.3.1

- add single-layer Wii disc playback on Linux with the LG GP63EX70 RF02

## 0.3.0

- add Linux GameCube playback directly from physical discs in an LG GP63EX70 RF02 drive
- include the reviewed Dolphin 2609a runtime, controller and graphics settings, and the Linux disc-stream helper
- keep GameCube disc data in bounded RAM buffers, with validated sectors and background read-ahead
- preserve Dolphin saves and controller profiles, and initialize new profiles with Vulkan and hybrid shader compilation
- retain drive and stream ownership until restoration and orderly emulator shutdown complete
- include exact Dolphin and dependency sources, licenses, runtime inventories, and archive-integrity checks

## 0.2.9

- preserve existing partial images and retain completed images when finalization fails
- close files after failed settings or emulator configuration writes
- reject named pipes as image or settings files without blocking
- close connections accepted while the disc server is shutting down
- protect source and unrelated directories from release-build cleanup

## 0.2.8

- keep the interface responsive while preparing xemu, importing firmware,
  and waiting for safe drive cleanup on quit
- apply queued drive choices before starting another drive scan
- retain the requested xemu choice when setup fails and show its actual
  error; on Windows, show the expected path when included xemu is missing
- serialize settings writes so concurrent UI and drive changes cannot
  overwrite each other; preserve both firmware files when dropped together
- enforce xemu helper time limits even when a helper continuously writes output
- test the complete Windows package after relocation, forced termination,
  and restart, including runtime setup and preservation of existing user files

## 0.2.7

- choose a physical drive from Play or Preserve, including multiple USB or
  SATA drives and separate units of the same model
- keep explicit drive choices across restarts and reconnects; Automatic
  prefers a drive with media and keeps the active session on its drive
- allow switching away from a failed restoration while retaining that
  drive's cleanup ownership and warning separately
- keep Windows reconnect recovery tied to the selected physical device and
  revalidate its identity before reopening a stale command channel
- verify retained disc state before cleanup writes and keep failed partial
  activation owned until restoration succeeds

## 0.2.6

- import valid BIOS and boot ROM files independently of xemu setup, keep
  imported firmware visible, and show the actual setup error
- make **Use included xemu** select the packaged runtime and keep that choice
  when GDOX is moved or updated
- add experimental Windows USB support for exact `GP57EB40 PB00` drives with
  XGD2 Wave 2 discs; game-sector reads and restoration are verified
- credit Hexode for the GP57 and ASUS drive testing and record reported
  Assassin's Creed playback with `ASUS DRW-24D5MT 2.00`

## 0.2.5

- add an experimental Windows native SATA interface for exact
  `ASUS DRW-24D5MT 2.00` drives with XGD2 Wave 2 discs
- verify game-sector reads and restoration through the diagnostic connection;
  native desktop detection and gameplay remain to be tested

## 0.2.4

- let the ASUS SDRW-08D1S-U/A202 finish safe restoration after its disc is
  removed once all ten volatile-memory fields verify at stock
- release the stale Windows command channel after a confirmed ASUS USB
  disconnect, whose power loss has already cleared the drive's volatile state

## 0.2.3

- add exact-gated experimental Original Xbox support for the
  `HL-DT-ST DVDRAM SP80NB80 RF02` at USB `0e8d:1887`
- restrict the SP80 profile to the remotely confirmed XGD1 register map and a
  conservative 32-sector read ceiling; live activation, play, and restoration
  still require physical validation

## 0.2.2

- add exact GP63EX70/RF02 support for Wave 1 XGD2 discs

## 0.2.1

- allow playback after a rejected legacy Xbox hard-disk migration when the
  same-size source remains and saved games validate
- make the included clean Xbox hard disk and separate save storage clear in the
  interface
- simplify public package names and replace duplicate checksum files with one
  signed checksum manifest
- publish GDOX, xemu, and libnbd corresponding source in one archive
- document the Linux/Proton ASUS A202 XGD2 validation boundary

## 0.2.0

- add Xbox 360 image playback on Windows x86-64, Linux x86-64, and Steam Deck
- add Xbox 360 physical playback through the exact GP63EX70/RF02 profile: XGD2
  on Windows, Linux, and Steam Deck; XGD3 on Linux and Steam Deck
- keep automatic disc detection available from the Windows notification area,
  macOS menu bar, and compatible Linux desktops
- preserve Original Xbox and Xbox 360 saves and profiles without keeping game
  content, shader caches, or session files
- improve Xenia title compatibility and Steam Deck performance
- harden disc switching, emulator shutdown, storage migration, runtime
  verification, and release packaging

## 0.1.4

- stop background controller input from activating gdox navigation, links, or
  quit while xemu is running; controller navigation now resumes only after
  gdox regains focus and every button has been released
- simplify internal session commands, desktop state, optical discovery, build
  layers, version metadata, and platform tests without changing supported
  hardware

## 0.1.3

- exact `ASUS SDRW-08D1S-U A202` support for original Xbox discs through the
  stock Windows optical driver
- verified volatile activation, high-LBA XDVDFS reads, live play, and complete
  restoration on the tested Initio `13fd:1640` USB bridge
- ASUS reads are limited to the validated 32-sector transfer size
- ASUS tray handling is manual; GDOX never sends load or eject commands to this
  mechanism

## 0.1.2

- exact `HL-DT-ST DVDRAM GP65NB60 PB00` support, including guarded recovery of the
  known auxiliary-state corruption left by older Drive Reporter builds
- verified PB00 activation, XDVDFS reads, live play, and restoration on
  windows with the stock optical driver
- PB00 reads on windows are limited to the validated 32-sector transfer size
- restrained desktop high-dpi scaling for 4k displays

## 0.1.1

- exact `HL-DT-ST GP08NU10 JE01` profile behind the Prolific PL-2507 USB
  bridge, with guarded volatile activation and restoration

## 0.1.0

first public development release.

- live original xbox disc playback through the stock
  `HL-DT-ST GP63EX70 RF02`
- playable xiso and full-disc preservation with verification, hashes, and
  evidence files
- read-only playback from preserved images
- linux, steam deck, macos, and windows packages with matching xemu builds
- steam deck gaming mode install and controller handoff
- android arm64 test build with the disc reader inside QEMU
- bounded optical recovery, clean disconnect handling, and exact read errors
- private firmware, hdd, settings, saves, and preservation output
- deterministic tests, privacy checks, and reproducible package tools
