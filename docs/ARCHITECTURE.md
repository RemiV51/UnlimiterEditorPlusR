# Architecture

## Purpose

Unlimiter Editor Plus is a 32-bit Windows DLL that adds tools to the TrackMania United Forever editor when it is loaded with TMUnlimiter.

The project adds:

- Terraform mode
- Oversize mode
- Copy, cut, paste, turn, raise/lower, select-all, and delete operations
- A backdrop behind the block panel
- Debug logging and optional function tracing

It is a native in-process modification. It reads game objects from memory, calls selected game functions, and replaces two editor method-table entries.

## Load and compatibility

The entry point is `DllMain()` in `src/editor_plus.cpp`.

At process attachment, it:

1. Creates or truncates `UnlimiterEditorPlus.log` next to the DLL.
2. Detects the game's ASLR shift relative to its expected load address.
3. Optionally reads `debug: 1` from `description.yaml` and enables function tracing.
4. Finds and validates the loaded TMUnlimiter module.
5. Verifies the known entry bytes of the game functions and method-table slots.
6. Creates the editor method-table stubs.
7. Registers an exception handler.

The project supports TMUnlimiter 2.0 and newer. `src/host.h` locates host-specific features dynamically, while fixed game offsets are checked before they are used. If the host or game layout does not match, the DLL disables itself instead of continuing with guessed addresses.

The Windows compatibility layer in `src/compat.h` provides exception handling and calling-convention helpers for both Microsoft C++ and MinGW-w64 builds.

## Injection and event loop

TMLoader loads the DLL. The `EditorPlusExport` export exists for the loader/import mechanism and for the basic load test.

The mouse method-table entry is replaced with `MouseStub`. It saves the CPU registers, calls `OnMouse()`, restores the registers, and jumps to the original mouse function.

`OnMouse()` captures:

- Cursor coordinates
- Left-button placement state
- Right-button rotation state
- Mouse-wheel input
- Height changes
- Alt/view movement state

It records events for processing outside the game's event code. The timer callback `OnTimer()` runs approximately every 15 ms and:

- Detects whether the editor was closed.
- Creates or refreshes the custom panel.
- Updates Oversize state and block-icon fading.
- Processes Copy mode actions.
- Processes Terraform and Oversize button clicks.

Only one timer callback is processed at a time. This reduces reentrancy around game objects and loading operations.

## Main source modules

| Module | Responsibility |
|---|---|
| `src/editor_plus.cpp` | DLL entry point, compatibility checks, method-table hooks, mouse stub, timer, and exception handling |
| `src/game.h` | Game-memory field offsets, function declarations, memory helpers, logging, and code-signature checks |
| `src/host.h` | TMUnlimiter detection, version discovery, host class access, and rebuild-function discovery |
| `src/panel.h` | Custom frame backdrop and editor buttons |
| `src/terrain.h` | Terraform drag calculation, terrain chains, validity checks, and area application |
| `src/oversize.h` | Vanilla/Oversize cursor handling and icon fading |
| `src/copy.h` | Copy mode state, mouse input, selection, tool actions, and frame updates |
| `src/copy_clip.h` | Track snapshotting and conversion of placed blocks into copy items and tiles |
| `src/copy_mark.h` | Blue selection previews and red invalid-placement previews |
| `src/copy_panel.h` | Copy-mode control panel and status messages |
| `src/copy_paste.h` | Placement planning, paste, cut, delete, undo integration, and terrain restoration |

## User interface

The existing block-editor frame is located from the editor object's UI fields. The addon adds controls into that frame at fixed screenshot-space positions.

The normal block panel gets a backdrop control behind the block icons. The backdrop captures clicks that would otherwise land beside an icon and fall through to the track.

Three buttons are created beside the bulldozer:

- Terraform
- Oversize
- Copy

In Copy mode, the block panel is covered by a tool panel containing selection, copy, cut, paste, turn, and delete controls.

The custom controls use the game's icon, layout, bitmap, and mouse-control objects. Consequently, they follow the existing interface scaling and rendering model.

## Terraform mode

Terraform mode replaces the normal `PlaceArea` call only for terrain placements.

The implementation:

1. Resolves the selected block or border to a terrain zone.
2. Reads the start and end coordinates of the editor drag.
3. Normalizes all terrain columns into a common chain representation.
4. Converts the starting column to the desired target height and terrain.
5. Checks every tile and all neighbouring tiles for validity.
6. Skips invalid tiles.
7. Applies valid rectangles through the game's terrain-area function.

The temporary terrain-tool object contains the memory layout expected by the game's terrain code. The implementation also preserves and restores the game's terrain arrays and history objects.

The operation remains integrated with the normal preview, sounds, and undo behavior.

## Oversize mode

Oversize mode is available only for tracks marked as Vanilla. TMUnlimiter tracks already support expanded track sizes.

When disabled for Vanilla tracks, the mouse cursor is clamped to the track dimensions while accounting for the block's width, height, and depth.

When enabled:

1. The cursor can move within the TMUnlimiter 256 × 256 × 256 limit.
2. The addon determines which block types may exist outside the normal track area.
3. It progressively loads and checks block articles in small batches.
4. It fades icon materials for folders or blocks that cannot fit outside.

A block may be allowed outside only when it uses the ground version and has no separate air version. The check is based on the block's loaded game object rather than a static block list.

## Copy mode

Copy mode does not use an external file format. It creates an in-memory track snapshot using the same saver, memory, and track-loader objects used by the game.

The snapshot is loaded in a temporary track object. The addon then:

1. Enumerates every placed block.
2. Calculates every grid tile occupied by each block.
3. Keeps only items touched by the selected bounding box.
4. Stores each item relative to the selection corner.
5. Applies rotation to item coordinates.
6. Prepares terrain and block variants for paste.

### Selection

The selection is a 3D area. The mouse drag determines its horizontal footprint; the mouse wheel or height controls extend it vertically.

Copy mode supports:

- Manual drag selection
- Selection of everything on the track
- Clear selection
- Copy
- Cut
- Paste
- Right-click or button rotation
- Height adjustment
- Delete

Blocks belong to a selection if any occupied tile is inside the box. Terrain is included for the relevant columns.

### Paste planning

Before paste, `copy_paste.h` calculates the terrain and block states for the destination. It marks:

- Blue: an item that will be placed
- Red: terrain or blocks that cannot be placed

Terrain is planned before ordinary blocks. The paste order also accounts for raised terrain and for blocks that must be rebuilt after undo-like operations.

For each item, the addon calls the TMUnlimiter rebuild function or the editor placement check. A successful paste, cut, or delete operation is closed with the game's normal `UndoStep` integration.

Copy mode is limited to the lowest 64 storeys. A copy also remains tied to the environment/block collection from which it was taken.

## Memory and undo model

The project uses several temporary game objects:

- Terrain tool and state arrays
- Track snapshot and loaded snapshot result
- Highlight marks and scene nodes
- Interface icons and controls
- Copied block references

References are retained during Copy mode and released when the editor closes or the snapshot is replaced.

The addon can modify the track through existing block rebuild and removal methods. It performs paste, cut, and delete as normal editor operations so that the result participates in the game's undo stack.

## Logging and debugging

The log file is recreated at DLL attachment and records:

- Game and TMUnlimiter versions
- Compatibility checks
- Mode changes
- Copy and paste statistics
- Terrain decisions
- Oversize block scans
- Internal failures and exceptions

Optional tracing can be enabled with `debug: 1` at the top level of `description.yaml`, next to the DLL. Detailed trace output can be very large and may slow the game.

The Linux branch uses `SAFE_TRY` and `SAFE_EXCEPT` compatibility macros and function-address helpers from `src/compat.h`.

## Build paths

### Windows

Visual Studio 2022 or Visual Studio Build Tools with C++ must be installed.

`build.bat` uses `vswhere.exe` to locate the toolchain, initializes the x86 environment, compiles `src/editor_plus.cpp`, and links `build/UnlimiterEditorPlus.dll`.

### Linux

Install a 32-bit MinGW-w64 toolchain and run:

```sh
./build.sh
```

By default, the script uses `i686-w64-mingw32-g++` and `i686-w64-mingw32-windres`. Set `CXX` or `WINDRES` to override those tool names.

The Linux build produces the Windows 32-bit DLL for use in Wine or Windows.

## Extension and maintenance

When changing editor behavior, keep compatibility checks in `src/game.h` aligned with all fixed addresses and method-table assumptions.

Before changing Copy mode:

- Check the block item and tile limits.
- Preserve reference counting for temporary block objects.
- Verify selection and terrain cleanup.
- Test cut/copy/paste/undo as complete operations.

Before changing the UI:

- Verify frame scaling and control offsets.
- Keep controls hidden during test drives or when the interface is hidden.
- Preserve existing click and Alt/view behavior.
