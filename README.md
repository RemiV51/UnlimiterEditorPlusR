# Unlimiter Editor Plus

An add-on for the track editor of [TMUnlimiter](https://unlimiter.net/) (TrackMania United Forever; not tried with Nations Forever).

> ## ⚠ ONLY FOR TMUnlimiter 2.0.9-rc.1
> It was made for and tested with this one version. It uses places inside TMUnlimiter that move with every release, so
> **with any other version, or without TMUnlimiter, it switches itself off** and the editor stays as it was.

## What it adds
- **Terraform button** (two mountains, left of the bulldozer). While it is blue, dragging a terrain block makes a filled hill
  at ground level with matching edges, like in the original editor. Tiles that would be invalid are skipped. A drag is one undo step.
- **Oversize button** (small square in a dashed square). For tracks with the track version *Vanilla*:
  - Off: the cursor stays inside the normal building area.
  - On: the cursor can go up to 256 x 256 x 256. While it is outside, blocks that cannot be placed there are see-through.
    Allowed outside are blocks that only have a ground version, which the original game can load there as well.
  - On TMUnlimiter tracks the button is grey: they can have any size already.
- **A panel behind the block icons.** Clicking beside an icon selects the block instead of building behind it.

## Install
You need [TMLoader](https://tomashu.dev/) with CoreMod 1.0.11 or newer and TMUnlimiter **2.0.9-rc.1**.
1. Close the game and TMLoader.
2. Unpack the folder `UnlimiterEditorPlus` from the zip into `%LOCALAPPDATA%\TMLoader\database\TmForever\products\`.
3. Start TMLoader and add *Unlimiter Editor Plus* to a profile that has TMUnlimiter 2.0.9-rc.1.

To remove it, take it out of the profile or delete the folder.

## The buttons are missing?
Look at the first lines of `UnlimiterEditorPlus.log`, next to the DLL in the folder `UnlimiterEditorPlus\<version>`:
- `SWITCHED OFF: this is another version of TMUnlimiter`: select 2.0.9-rc.1 in the profile.
- `SWITCHED OFF: TMUnlimiter is not loaded`: add TMUnlimiter to the profile.
- `game does not match`: another mod changed the same part of the editor, or the game is another version.

## Good to know
- Keep a backup of important tracks. This is an early version.
- Terraform changes only terrain. Custom terrain blocks inside the dragged area are replaced.
- Turning oversize on for the first time in an editor session checks all blocks, which takes about a second.

## Building
Visual Studio 2022 with C++. `build.bat` builds the DLL.
