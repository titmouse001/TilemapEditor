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
| Ctrl+N / O / S | new / open / save | F1 Help window | F11 fullscreen |
| + / - , Ctrl+Wheel | zoom the map in / out (around the mouse) | Ctrl+0 | reset zoom to the configured default |
| L | Line tool (joined) | M | toggle "Brush As Pattern" |
| K | lock / unlock the current layer | | |
| Drag the grey splitter | re-flows the tile picker |

Menus follow the old editor (File, Edit, Brush, Layer, Map) plus View and Help.

## New tools
**Zoom** (View menu): 25% to 800%. *Reset Zoom* returns to `MapScale` / `MapScalePercent` from Configuration.xml.

**Line** (Edit menu): press where the line starts, drag, release where it ends - a live preview is shown and
nothing is drawn until you release (Esc cancels). One undo removes the whole line.
* *Line (Joined)*: the brush is chained end to end along the line, so a 3 wide road piece gives 3 wide pieces that touch.
* *Line (Overlap)*: the brush is stamped on every cell (a thick continuous line; later stamps overwrite earlier ones).

**Brush As Pattern** (Edit menu, a toggle): the brush becomes a repeating tile mask laid over the map (aligned to the
map grid, like the pattern fill). Draw, Draw Random and Line then paint single cells, taking the tile the mask has at that
spot, so strokes always line up. Draw Random picks a random tile from the brush instead.

## Help window
*Help > Help* (or F1) opens a second window with a scrolling, word-wrapped help text. It is a child of the editor window,
so it stays on top of it, and it takes the focus when it opens. Scroll with the wheel, arrows, PgUp/PgDn, Home/End or the
scroll bar; close it with Esc, F1 or its close button (the editor gets the focus back). Mouse and keyboard events in the
help window never reach the editor. The text lives in `HelpText.h` - edit it there (headings, paragraphs and bullets).
*Help > About MapEdit* is the old About box.

## Layers: locking, clearing, New Map
**Lock** (Layer menu, or `K`): a locked layer refuses every edit - draw, fill, line, waypoints (W/E/T), fill edge and
clear - and the cursor shows "not allowed" with a message in the status bar. Picking a brush from it still works, and
Undo still works. A locked layer can't be removed, and *Map > Clear All Layers* leaves it alone (and tells you). The Layer
menu shows `[locked]` / `[hidden]` next to each layer. The lock is enforced inside the layer itself, so no tool can bypass it.
Defaults come from the config: `Layer3Locked = 1` locks the layer that `Layer3` names whenever it is created or a map is
opened (locks are session state, not saved in .map files).

**Clearing**: *Map > Clear Current Layer* (same as *Layer > Clear Layer*) clears just the layer you are on, back to what a
fresh layer holds (tile 0 for the first layer, tile 1 / transparent for the others). *Map > Clear All Layers* clears all
unlocked layers and is **one** undo step. (The old Layer > Clear filled even the first layer with tile 1; now both clears agree.)

**New Map** has a tick box "Add the N configured layers", which creates every layer named in Configuration.xml
(Layer1..Layer9) up front. It remembers your last choice; `NewMapAddLayers` sets the starting state.

## Configuration.xml
Same format. Image paths that don't exist are also looked up by file name next to the exe.
New optional keys: `TileWidth/TileHeight`, `PickerScale` (2), `MapScale` (1), `WheelScrollTiles` (1),
`MapScalePercent` (e.g. 150), `Layer1Locked`..`Layer9Locked`, `NewMapAddLayers`, `Font`, `FontSize`, `UIFontSize`, `PathCounterLayer`, `WayPointLayer`.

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
