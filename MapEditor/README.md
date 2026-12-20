# Map Editor - SDL3 port

Port of the SDL2 map editor onto your half-started SDL3 project.
Needs SDL3, SDL3_image and SDL3_ttf. **No tinyxml.**

## Files to add to your Visual Studio project
All `.h` / `.cpp` in this folder (the old SDL2 sources are not needed any more).
Sources: `main Manager Config MapFile InputDialog Waypoints WinMenu`.
Copy `Configuration.xml` and `GOTHIC.TTF` next to the exe.
Or just use the included `CMakeLists.txt` (VS: File > Open > Folder).
Needs C++20.

## Controls (same as before unless noted)
| | |
|---|---|
| Tile picker | drag with left / right mouse = left / right brush |
| Map | left / right button paints with the left / right brush (centred on the cursor) |
| Arrows, mouse wheel | scroll the view under the mouse (Shift+wheel = sideways) |
| 1-9 | choose layer | Space | hide / show current layer |
| P | Pick Brush (drag over the map, Esc cancels) | U / Ctrl+Z | undo |
| N | step left brush to next tile ids | W / E / T | waypoint place / relocate / build path counter |
| Ctrl+N / O / S | new / open / save | F1 About | F11 fullscreen |
| Drag the grey splitter | re-flows the tile picker |

Menus are identical to the old editor (File, Edit, Brush, Layer, Map, Help).

## Configuration.xml
Same format. Image paths that don't exist are also looked up by file name next to the exe.
New optional keys: `TileWidth/TileHeight`, `PickerScale` (2), `MapScale` (1), `WheelScrollTiles` (1),
`Font`, `FontSize`, `UIFontSize`, `PathCounterLayer`, `WayPointLayer`.

## .map files
Binary format is unchanged - old maps open, new maps open in the old editor.

## What changed vs the SDL2 version (on purpose)
* Rendering is `SDL_Renderer` + textures (was surface blits); tiles scale with nearest-neighbour.
* tinyxml -> built-in parser (`Config.cpp`); Win32 open/save dialogs -> `SDL_ShowOpenFileDialog`.
* Native Win32 menu bar (from your base) replaces the hand drawn menus; New/Resize use an in-app dialog.
* Undo: one stroke (a drag, a fill, a menu action) = one undo, and only changed tiles are stored.
* Strokes are interpolated, so fast mouse moves leave no gaps.
* Fill happens once per click (the old one re-filled every frame while the button was down).
* Flood fill can no longer loop forever with patterns, and clicking off the map is safe.
* Resizing fills new area with each layer's clear value (old: 0 even on upper layers).
* After Open, the waypoint counter continues after the highest waypoint (old: restarted at the start value).
* Opening a file keeps your map if the file is bad, and loads all layers whatever their names.
* Wheel up scrolls up (the old one was inverted).
* `KeyboardScrollSpeed` is ignored: key repeat now comes from the OS.
* The old A* experiment (`findpath`, `stlastar`, `fsa`) was commented out in the old code and is not ported.

## Fixes made to the base project
* `IMG_Init/IMG_Quit` do not exist in SDL3_image 3.x - removed.
* Hard-coded `e:/blocks99-fs8.png` and font path -> configuration.
* `TileClipboard::copyFromMapLayer` (resize + push_back, x/y swapped) rewritten.
* Circular include of `Tile.h` / `TileSet.h` and mixed-case includes cleaned up.
* Picker hit-testing used the image's column count while drawing wrapped at the frame width - now both use the same grid.
* Resources are released in `shutdown()` before SDL quits (static singleton destructed after `SDL_Quit`).
