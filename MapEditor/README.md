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
| Q | Waypoints mouse mode (also in the Edit menu) |
| Ctrl+N / O / S | new / open / save | F1 Help window | F11 fullscreen |
| + / - , Ctrl+Wheel | zoom the map in / out (around the mouse) | Ctrl+0 | reset zoom to the configured default |
| L | Line tool (joined) | M | toggle "Brush As Pattern" |
| K | lock / unlock the current layer | | |
| Drag the grey splitter | re-flows the tile picker |

Menus follow the old editor (File, Edit, Brush, Layer, Map) plus View and Help.

## New tools
**Zoom** (View menu): 25% to 800%. *Reset Zoom* returns to `<View MapScale / MapScalePercent>` from Configuration.xml.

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
Defaults come from the config: `Locked="1"` on a `<Layer>` line locks that layer whenever it is created or a map is
opened (locks are session state).

**Clearing**: *Map > Clear Current Layer* (same as *Layer > Clear Layer*) clears just the layer you are on, back to what a
fresh layer holds (tile 0 for the first layer, tile 1 / transparent for the others). *Map > Clear All Layers* clears all
unlocked layers and is **one** undo step. (The old Layer > Clear filled even the first layer with tile 1; now both clears agree.)

**New Map** has a tick box "Add the N configured layers", which creates every layer enabled in Configuration.xml
up front. It remembers your last choice; `<Map AddLayers>` sets the starting state.

## Configuration.xml
One element per thing, settings as attributes. Anything left out uses the default.
Image paths that don't exist are also looked up by file name next to the exe.

| Element | Attributes (default) |
|---|---|
| `Tiles` | `Image` (blocks99-fs8.png), `Width` (16), `Height` (16) |
| `Numbers` (repeatable) | `From` (1), `To` (10), `Colour` (#FFFFFF), `Background` (#000000), `Plus` (0). Generated tiles, added after the tile image in file order; their id ranges are written to the log |
| `Arrows` (repeatable) | `Count` (36), `Blanks` (0), `Start` (0 = up), `Clockwise` (1), `Colour`, `Background`. Generated in file order along with `Numbers` |
| `HitMap` | `File` (HitMap.map), `TileLayer`, `HitLayer`, `AnimLayer` (layer names), `HitFill` (Empty), `AnimFill` (Empty). Used by File > New Hit Map (Ctrl+H). A fill is `Empty` or `SetName:value`, where the name is the `Name` of a `Numbers` or `Arrows` line |
| `Anim` | `FrameRate` (8), `ZeroId` (worked out from the loaded hit map). Anim menu: F8 load hit map, F5 play/stop, F6/F7 slower/faster, F9 show hits (off, colours, shaded by number). Hit colours are each set's `Background` |
| `Pan` | `Key` (Ctrl; also Shift, Alt, None), `Button` (Right; also Middle, Left). Hold the key and drag to scroll the map |
| `HitView` | `AlphaMin` (60), `AlphaMax` (200). Shaded hit view: each set's range is spread between these |
| `Font` | `File` (GOTHIC.TTF), `Size` (11), `UISize` (16) |
| `Map` | `Width` (128), `Height` (128), `AddLayers` (0) |
| `View` | `PickerScale` (2), `MapScale` (1), `MapScalePercent` (none), `WheelScrollTiles` (1) |
| `Layer` | `ID` (1-9, required), `Name` (required), `Role` (none, `Waypoints`, `PathCounter`), `Enabled` (1), `Locked` (0) |

`Enabled="0"` makes the editor ignore that line (not for layer 1). A map file that already has the layer still loads it.
The old `<integer>` / `<string>` format is no longer read. Mistakes in the file are reported through `SDL_Log`.

