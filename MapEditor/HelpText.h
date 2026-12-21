#pragma once

#include <vector>

// The text of the Help window.  Edit it here - the window wraps it to its own width.
//   Heading : a section title
//   Text    : a normal paragraph
//   Bullet  : an indented item with a bullet
//   Blank   : a bit of empty space
enum class HelpStyle { Heading, Text, Bullet, Blank };

struct HelpLine {
    HelpStyle style;
    const char* text;
};

inline const std::vector<HelpLine>& getHelpText() {
    static const std::vector<HelpLine> lines = {

        { HelpStyle::Heading, "Map Editor - Quick Help" },
        { HelpStyle::Text,    "The big area on the left is the map, the area on the right is the tile picker. "
                              "Pick tiles to make a brush, then paint the brush onto the map." },

        { HelpStyle::Heading, "Getting started" },
        { HelpStyle::Bullet,  "Drag over tiles in the picker with the LEFT mouse button to make the left brush. "
                              "Do the same with the RIGHT button to make the right brush. The brush size is shown in the title bar and status bar." },
        { HelpStyle::Bullet,  "Click or drag on the map. The left button paints with the left brush, the right button with the right brush. "
                              "The brush is centred on the cursor." },
        { HelpStyle::Bullet,  "Drag the grey splitter between the map and the picker to change how many tiles wide the picker is. The tiles re-flow to fit." },
        { HelpStyle::Bullet,  "Everything you paint can be undone with U or Ctrl+Z. One stroke, fill, line or menu action is one undo step." },

        { HelpStyle::Heading, "Mouse" },
        { HelpStyle::Bullet,  "Wheel - scroll the view under the mouse. Shift+Wheel scrolls sideways." },
        { HelpStyle::Bullet,  "Ctrl+Wheel - zoom the map in and out, around the mouse." },
        { HelpStyle::Bullet,  "Left / right button on the picker - pick the left / right brush." },
        { HelpStyle::Bullet,  "Left / right button on the map - paint with the left / right brush." },

        { HelpStyle::Heading, "Keyboard" },
        { HelpStyle::Bullet,  "Arrow keys - scroll the view under the mouse." },
        { HelpStyle::Bullet,  "1 to 9 - choose the layer to edit." },
        { HelpStyle::Bullet,  "Space - hide / show the current layer." },
        { HelpStyle::Bullet,  "K - lock / unlock the current layer." },
        { HelpStyle::Bullet,  "P - Pick Brush: drag over the map to turn that area of the current layer into a brush. Esc cancels." },
        { HelpStyle::Bullet,  "N - step every tile of the left brush on to the next tile id (handy for browsing the tile set)." },
        { HelpStyle::Bullet,  "U or Ctrl+Z - undo." },
        { HelpStyle::Bullet,  "L - Line tool (joined).   M - Brush As Pattern on / off." },
        { HelpStyle::Bullet,  "+ and - - zoom in and out.   Ctrl+0 - reset the zoom to the configured default." },
        { HelpStyle::Bullet,  "W, E, T - waypoint tools (see Waypoints below)." },
        { HelpStyle::Bullet,  "Ctrl+N, Ctrl+O, Ctrl+S - new, open and save a map." },
        { HelpStyle::Bullet,  "F1 - this help.   F11 - full screen." },

        { HelpStyle::Heading, "Drawing tools (Edit menu)" },
        { HelpStyle::Bullet,  "Draw - stamps the brush wherever you click or drag. Fast mouse movement leaves no gaps." },
        { HelpStyle::Bullet,  "Draw Random - each stamp shuffles the tiles of the brush first." },
        { HelpStyle::Bullet,  "Fill - flood fills the connected area of identical tiles. A single tile brush fills with that tile; "
                              "a bigger brush is repeated across the area as a pattern. It happens once per click." },
        { HelpStyle::Bullet,  "Fill Random - fills with random tiles taken from the brush, once, then goes back to Draw." },
        { HelpStyle::Bullet,  "Line (Joined) - press where the line starts, drag and release where it ends. A live preview is shown and nothing "
                              "is drawn until you release (Esc cancels). The brush is chained end to end along the line, so a 3 wide brush "
                              "gives 3 wide pieces that touch." },
        { HelpStyle::Bullet,  "Line (Overlap) - the brush is stamped on every cell, giving a thick continuous line. Later stamps overwrite "
                              "earlier ones, so use Joined for brushes with edge pieces." },
        { HelpStyle::Bullet,  "Brush As Pattern - a toggle. The brush becomes a repeating tile mask laid over the whole map. Draw and Line "
                              "then paint single cells using the tile the mask has at that spot, so separate strokes always line up. "
                              "Draw Random picks a random tile from the brush instead." },

        { HelpStyle::Heading, "Brush menu" },
        { HelpStyle::Bullet,  "Pick Brush - same as P." },
        { HelpStyle::Bullet,  "Shuffle LB / RB - shuffles the tiles of the left / right brush once." },

        { HelpStyle::Heading, "Layers" },
        { HelpStyle::Text,    "A map is a stack of layers, drawn from the first at the bottom. Upper layers start filled with tile 1, "
                              "the transparent block, so the layers below show through." },
        { HelpStyle::Bullet,  "Layer > Add / Remove - up to 9 layers. The first layer can not be removed." },
        { HelpStyle::Bullet,  "Hide / Show - only changes what is drawn. Hidden layers are still saved." },
        { HelpStyle::Bullet,  "Lock / Unlock (K) - a locked layer refuses every edit: draw, fill, line, waypoints, fill edge and clear. "
                              "You can still pick a brush from it, and Undo still works. A locked layer can not be removed and "
                              "Clear All Layers skips it. Locks are not saved in the .map file; the config can lock layers by default." },
        { HelpStyle::Bullet,  "Layer > Clear Layer, or Map > Clear Current Layer - clears only the current layer (tile 0 for the first "
                              "layer, tile 1 for the others)." },
        { HelpStyle::Bullet,  "The layer list at the bottom of the Layer menu shows [locked] and [hidden] and lets you pick a layer." },

        { HelpStyle::Heading, "Map menu" },
        { HelpStyle::Bullet,  "Clear All Layers - clears every unlocked layer. One undo brings them all back." },
        { HelpStyle::Bullet,  "ReSize - changes the map size, keeping what overlaps. Resizing can not be undone." },
        { HelpStyle::Bullet,  "Fill Edge - draws a one tile border round the current layer with the first tile of the left brush (tile 0 if there is no brush)." },

        { HelpStyle::Heading, "File menu" },
        { HelpStyle::Bullet,  "New - asks for the size. Tick \"Add the configured layers\" to create every layer named in Configuration.xml "
                              "straight away. Your choice is remembered." },
        { HelpStyle::Bullet,  "Open / Save - maps are .map files in the same format as the old SDL2 editor." },

        { HelpStyle::Heading, "View menu" },
        { HelpStyle::Bullet,  "Zoom In / Zoom Out - from 25% to 800%. Reset Zoom goes back to the size set in Configuration.xml." },

        { HelpStyle::Heading, "Waypoints and the path counter" },
        { HelpStyle::Bullet,  "W - drops the next waypoint on the transparent tile (tile 1) under the mouse on the current layer. "
                              "Waypoints are drawn as numbered black boxes joined by yellow lines." },
        { HelpStyle::Bullet,  "E - picks up the waypoint under the mouse. Press E again somewhere else to put it down." },
        { HelpStyle::Bullet,  "T - builds the path counter: the waypoints on the WayPointLayer layer (counterTemp) are turned into the "
                              "distance numbers on the PathCounterLayer layer (PathCounter). Both layers must exist and the second must "
                              "not be locked. Waypoints work in groups of four, two on each side of the track." },

        { HelpStyle::Heading, "Configuration.xml" },
        { HelpStyle::Bullet,  "TileImages, BaseImages - the tile pictures (ids carry on from one picture to the next)." },
        { HelpStyle::Bullet,  "MapWidth, MapHeight - size of the map at start up." },
        { HelpStyle::Bullet,  "Layer1 to Layer9 - the layer names. Layer1Locked to Layer9Locked set to 1 lock that layer by default." },
        { HelpStyle::Bullet,  "MapScale, MapScalePercent, PickerScale - the default zoom of the map and of the picker." },
        { HelpStyle::Bullet,  "NewMapAddLayers - starting state of the New Map tick box." },
        { HelpStyle::Bullet,  "WheelScrollTiles, Font, FontSize, UIFontSize, PathCounterLayer, WayPointLayer - see the README." },

        { HelpStyle::Blank,   "" },
    };
    return lines;
}
