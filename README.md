# Unlimiter Editor Plus

**Terraforming, copy and paste, and a tidier block panel for the track editor of [TMUnlimiter](https://unlimiter.net/)** (TrackMania United Forever).

| | Button | |
|---|---|---|
| [**Terraform**](#terraform) | Two mountains | Drag filled hills, like in the original editor |
| [**Oversize**](#oversize) | Small square in a dashed square | Keeps cursor and camera on the track, or lets you build outside it |
| [**Copy mode**](#copy-mode) | Two overlapping tiles | Move, turn, raise and repeat parts of a track |
| [**Backdrop**](#backdrop) | None, always on | A click beside a block icon no longer builds behind it |

The three buttons are at the bottom, left of the bulldozer. A button is blue while its mode is on.

> [!WARNING]
> This is an early version, **tested in the game only with TMUnlimiter 2.0.9-rc.1**. It should run with TMUnlimiter 2.0 and newer, but it uses
> parts inside TMUnlimiter that can change with every release. **Keep backups of your tracks**, and save under a new name after big changes.

## Install
You need [TMLoader](https://tomashu.dev/) with CoreMod 1.0.11 or newer, and TMUnlimiter 2.0 or newer.

1. Download `UnlimiterEditorPlus-0.6.0.zip` from the [releases page](../../releases/latest).
2. Close the game and TMLoader.
3. Unpack the folder `UnlimiterEditorPlus` from the zip into `%LOCALAPPDATA%\TMLoader\database\TmForever\products\`.
4. Start TMLoader and add *Unlimiter Editor Plus* to a profile that has TMUnlimiter.

To remove it, take it out of the profile, or delete the folder.

## Terraform
- Pick a terrain block and drag. You get a filled hill with matching edges, at ground level, whatever the height of the cursor.
- Drag on top of a hill to add another storey.
- Tiles where the terrain would be invalid are skipped. A drag is one undo step.
- Only terrain changes. Custom terrain blocks inside the dragged area are replaced.

With the button off, TMUnlimiter places terrain the way it always does: the same kind of drag only makes the outline of a hill.

## Oversize
For tracks with the track version *Vanilla*:

- **Off:** the cursor stays inside the normal building area, and so the camera no longer runs off with it.
- **On:** the cursor can go up to 256 x 256 x 256. While it is outside, blocks that cannot stand there are faded. The others only have a ground version, which the original game can load there too.

On TMUnlimiter tracks the button is grey: they can have any size already. Switching it on for the first time checks all blocks, which takes about a second.

## Copy mode
The block panel turns into a tool panel.

| To | Do this |
|---|---|
| Select a part | Drag over the track. **Scroll while dragging** to make the box higher or lower. |
| Select everything | **Select all**: everything that was built, without the empty ground around it |
| Take it | **Copy** or **Cut** |
| Turn it | Right click, or **Turn** |
| Raise or lower it | Scroll |
| Place it | Click on the track. **Paste** puts it where it is shown, at first the place it came from. |
| Remove it | **Delete** |
| Move the view | Hold Alt, as usual |

- Blue is what is selected or will be placed. **Red will not fit** and is left out.
- A block belongs to the box if any part of it is inside, so nothing is cut in half. Terrain comes along.
- Every paste, cut and delete is one undo step.
- The copy stays when you leave the mode, until you close the editor.

**Limits:** blocks with their own rotation or offset cannot be turned. Copy mode reaches 64 storeys up. A copy cannot be taken to another environment.

## Backdrop
The original editor has a panel behind the block icons, TMUnlimiter does not, so a click that just misses an icon
builds something on the track. The panel is back: a click beside an icon selects that block.

## Something is wrong?
Look at the first lines of `UnlimiterEditorPlus.log`, next to the DLL in `UnlimiterEditorPlus\0.6.0`:

| In the log | Meaning |
|---|---|
| `SWITCHED OFF: TMUnlimiter ... is too old` | Select TMUnlimiter 2.0 or newer in the profile |
| `SWITCHED OFF: TMUnlimiter is not loaded` | Add TMUnlimiter to the profile |
| `NOTE: Editor Plus was only tested with` | It runs, but nobody tried it with your version. If something is off, try 2.0.9-rc.1. |
| `game does not match` | Another mod changed the same part of the editor, or the game is another version |
| `copy: not available` | Copy mode does not work with your TMUnlimiter, the rest does |

When you report a problem, please add this file and your TMUnlimiter version. The log is started again with every start of the game. Nations Forever was not tried.

To log function names and their input parameters for debugging, add `debug: 1` at the top level of `description.yaml`, next to the DLL. The detailed trace is written to the same log file; remove the setting or change it to `debug: 0` to disable it. This produces a very large log and can slow the game while enabled.

## Building
You need Visual Studio 2022, or its Build Tools, with C++. `build.bat` builds `build\UnlimiterEditorPlus.dll`.

To cross-build from Linux, install a 32-bit MinGW-w64 toolchain and run `./build.sh`.
The script uses `i686-w64-mingw32-g++` and `i686-w64-mingw32-windres` by default;
set `CXX` or `WINDRES` to override the toolchain names.

For a technical overview of the implementation, see [Architecture](docs/ARCHITECTURE.md).

Changes: [CHANGELOG.md](CHANGELOG.md).

---
A fan project, not connected to Nadeo, Ubisoft or the author of TMUnlimiter.
