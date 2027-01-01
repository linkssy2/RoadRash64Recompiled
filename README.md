# Road Rash 64 Recompiled — 1.5.3

An unofficial PC recompilation. **Bring your own Road Rash 64 USA v1.0 ROM.**
Windows and experimental Linux builds require an x86-64 CPU with AVX. AVX2 is optional.

For Apple Silicon Macs running macOS 13 or newer, see the [macOS source build guide](docs/MACOS.md).

<a href="https://recomplauncher.com/game/roadrash64recompiled"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

## RecompLauncher on Windows and Linux

In builds containing `recomplauncher.json`, select your own USA v1.0 ROM (.z64, .v64, .n64 or a ZIP with one ROM) in Easy Setup. After the game verifies and imports it, Play goes straight to the game. Use Game Settings to adjust graphics, rumble and volume.

Managed play uses the launcher's data folder (`RECOMPLAUNCHER_DATA`), even with portable mode enabled. Standalone saves stay where they are. Cloud Saves covers the `saves/` folder and `achievements.txt`. To bring in standalone progress, close the game, back up both folders and copy those items into the managed data folder before playing.

## Start playing

1. Extract the complete Windows or Linux package to a writable folder.
2. **Windows:** open `RoadRash64Recompiled.exe`.
   **Linux:** make `RoadRash64Recompiled-x86_64.AppImage` executable and open it.
3. Choose **Select Game ROM**, select your supported ROM, then **Start Game**.
4. Open **Settings** to configure your controller, graphics and audio.

Keep the extracted files together and retain your saves/settings when updating.
Windows users can use `RoadRash64DirectStart.exe` to skip the launcher after setup.
For Linux requirements or AppImage startup help, see [Linux help](docs/LINUX_EXPERIMENTAL.md).

## Settings and optional mods

- Start with **50–60% Draw Distance**. At 100%, the entire map can load and reduce performance, especially in multiplayer.
- Install the separate **texture mod** or **More Characters** download through **Settings → Mods**. Extract the texture ZIP first to obtain its RTZ.
- For MK64 tracks, use the importer in **Settings → Mods** and supply your own supported Mario Kart 64 USA ROM. No ROMs or converted tracks are included.
- **Extreme Traffic** adds denser traffic with room for up to 64 cars in solo Thrash, local multiplayer and online races. Big Game and Big Game Co-op retain their existing traffic rules. See [Extreme Traffic](docs/extreme-traffic.md) for verification limits.- MK64 tracks/items and online play remain experimental. Online players need matching builds (protocol **72**) and matching imported packs.

## Help and details

- [What's new](RELEASE_NOTES.md) · [Race options and controls](docs/LOCAL_RACE_OPTIONS_RELEASE.md)
- [Project details and AI disclosure](docs/PROJECT_DETAILS.md) · [Credits](CREDITS.md) · [Legal notices](LEGAL.md)
- Developers: [Building](BUILDING.md) · [Source guide](docs/SOURCE_READABILITY.md) · [Contributing](CONTRIBUTING.md)

Detailed documentation is in `docs/`; source code and optional mods are separate downloads.
