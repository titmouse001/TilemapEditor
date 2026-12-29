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
        { HelpStyle::Text,    "The left area is the map; the right area is the tile picker. "
                              "Pick tiles to make a brush, then paint on the map." },

        { HelpStyle::Heading, "Getting started" },
        { HelpStyle::Bullet,  "Drag over the picker with the left button to set the left brush; the right button sets the right brush. "
                              "Brush size is shown in the title and status bars." },
        { HelpStyle::Bullet,  "Click or drag on the map to paint. The brush is centred on the cursor." },
        { HelpStyle::Bullet,  "Drag the splitter between the map and picker to resize the picker. Tiles re-flow to fit." },
        { HelpStyle::Bullet,  "{U} or {Ctrl+Z} undoes. One stroke, fill, line or menu action is one undo step." },

        { HelpStyle::Heading, "Mouse" },
        { HelpStyle::Bullet,  "{Wheel} - scroll. {Shift+Wheel} - scroll sideways." },
        { HelpStyle::Bullet,  "{Ctrl+Wheel} - zoom around the mouse." },
        { HelpStyle::Bullet,  "{Left} / {Right} button - on the picker, sets the left / right brush; on the map, paints." },

        { HelpStyle::Heading, "Keyboard" },
        { HelpStyle::Bullet,  "{Arrow keys} - scroll." },
        { HelpStyle::Bullet,  "{1} to {9} - choose the layer." },
        { HelpStyle::Bullet,  "{Space} - hide / show the current layer." },
        { HelpStyle::Bullet,  "{K} - lock / unlock the current layer." },
        { HelpStyle::Bullet,  "{P} - Pick Brush: drag over the map to turn that area into a brush. {Esc} cancels." },
        { HelpStyle::Bullet,  "{N} - step every tile of the left brush to the next tile id (handy for browsing the tile set)." },
        { HelpStyle::Bullet,  "{U} or {Ctrl+Z} - undo." },
        { HelpStyle::Bullet,  "{L} - Line tool (joined).   {M} - Brush As Pattern on / off." },
        { HelpStyle::Bullet,  "{+} and {-} - zoom.   {Ctrl+0} - reset zoom to the configured default." },
        { HelpStyle::Bullet,  "{W}, {E}, {T}, {Q} - waypoint tools (see Waypoints below)." },
        { HelpStyle::Bullet,  "{Ctrl+N}, {Ctrl+O}, {Ctrl+S} - new, open, save." },
        { HelpStyle::Bullet,  "{F1} - this help.   {F11} - full screen." },

        { HelpStyle::Heading, "Drawing tools (Edit menu)" },
        { HelpStyle::Bullet,  "Draw - stamps the brush where you click or drag. Fast movement leaves no gaps." },
        { HelpStyle::Bullet,  "Draw Random - each stamp shuffles the brush tiles." },
        { HelpStyle::Bullet,  "Fill - flood fills matching tiles. A single-tile brush fills with that tile; a bigger brush repeats "
                              "as a pattern. Once per click." },
        { HelpStyle::Bullet,  "Fill Random - fills with random tiles from the brush, once, then returns to Draw." },
        { HelpStyle::Bullet,  "Line (Joined) - press, drag, release. A live preview shows; {Esc} cancels. The brush is chained end to end, "
                              "so a 3-wide brush gives 3-wide pieces that touch." },
        { HelpStyle::Bullet,  "Line (Overlap) - stamps the brush on every cell, giving a thick continuous line. Later stamps overwrite "
                              "earlier ones; use Joined for brushes with edge pieces." },
        { HelpStyle::Bullet,  "Brush As Pattern - toggle. The brush becomes a repeating mask over the map, so separate strokes line up. "
                              "Draw Random picks a random tile from the brush instead." },

        { HelpStyle::Heading, "Brush menu" },
        { HelpStyle::Bullet,  "Pick Brush - same as {P}." },
        { HelpStyle::Bullet,  "Shuffle LB / RB - shuffles the tiles of the left / right brush once." },

        { HelpStyle::Heading, "Layers" },
        { HelpStyle::Text,    "A map is a stack of layers, drawn from the first at the bottom. Upper layers start empty (tile 1), "
                              "so the layers below show through." },
        { HelpStyle::Bullet,  "Layer > Add / Remove - up to 9 layers. The first layer can not be removed." },
        { HelpStyle::Bullet,  "Hide / Show - only changes what is drawn. Hidden layers are still saved." },
        { HelpStyle::Bullet,  "Lock / Unlock ({K}) - a locked layer refuses every edit. You can still pick a brush from it and Undo "
                              "still works. Locks are not saved; the config can lock layers by default." },
        { HelpStyle::Bullet,  "Layer > Clear Layer - clears only the current layer (tile 0 for the first layer, tile 1 otherwise)." },
        { HelpStyle::Bullet,  "The layer list at the bottom of the Layer menu shows {[locked]} and {[hidden]} and lets you pick a layer." },

        { HelpStyle::Heading, "Map menu" },
        { HelpStyle::Bullet,  "Clear All Layers - clears every unlocked layer. One undo brings them all back." },
        { HelpStyle::Bullet,  "ReSize - changes the map size, keeping what overlaps. Not undoable." },
        { HelpStyle::Bullet,  "Fill Edge - draws a one-tile border round the current layer with the first tile of the left brush "
                              "(tile 0 if there is no brush)." },

        { HelpStyle::Heading, "File menu" },
        { HelpStyle::Bullet,  "New - asks for the size. Tick \"Add the configured layers\" to create every layer enabled in "
                              "Configuration.xml. Your choice is remembered." },
        { HelpStyle::Bullet,  "Open / Save - .map files, same format as the old SDL2 editor." },

        { HelpStyle::Heading, "View menu" },
        { HelpStyle::Bullet,  "Zoom In / Zoom Out - 25% to 800%. Reset Zoom returns to the size in Configuration.xml." },

        { HelpStyle::Heading, "Waypoints and the path counter" },
        { HelpStyle::Bullet,  "{W} - drops the next waypoint on the current layer, which must be configured as Waypoints. Waypoints are "
                              "drawn as numbered black boxes joined by yellow lines." },
        { HelpStyle::Bullet,  "{E} - picks up the waypoint under the mouse. Press {E} again elsewhere to put it down." },
        { HelpStyle::Bullet,  "Edit > Waypoints ({Q}) - mouse mode for waypoints. Click an empty cell to place one, drag one to move it, "
                              "or click one to pick it up and click again to put it down. {Q} again, choosing tiles or a tool, or changing "
                              "layer returns to the previous mode. A waypoint still being carried goes back where it was." },
        { HelpStyle::Bullet,  "{T} - builds the path counter: waypoints become distance numbers on the PathCounter layer. Both layers "
                              "must exist and PathCounter must not be locked. Place waypoints in pairs, one on each side of the track, going round in the "
                              "direction of the race. The first pair is the start line. Add more pairs on tight corners." },

        { HelpStyle::Heading, "Configuration.xml" },
        { HelpStyle::Bullet,  "Tiles - Image, Width, Height. Numbers and Arrows - generated tiles, ids carry on after the image." },
        { HelpStyle::Bullet,  "HitMap - File > New Hit Map (Ctrl+H): the tile image in order, plus hit and animation layers." },
        { HelpStyle::Bullet,  "Anim menu: F8 load a hit map, F5 play/stop, F6 slower, F7 faster." },
        { HelpStyle::Bullet,  "F9 shows the loaded hit map over the tiles: off, colours, shaded by number." },
        { HelpStyle::Bullet,  "Ctrl + right drag scrolls the map (change it with <Pan> in Configuration.xml)." },
        { HelpStyle::Bullet,  "Font - File, Size, UISize." },
        { HelpStyle::Bullet,  "Map - Width, Height of the map at start up. AddLayers is the starting state of the New Map tick box." },
        { HelpStyle::Bullet,  "View - PickerScale, MapScale, MapScalePercent, WheelScrollTiles." },
        { HelpStyle::Bullet,  "Layer - one line each: ID (1 to 9), Name, Role (Waypoints or PathCounter), "
                              "Enabled, Locked." },
        { HelpStyle::Blank,   "" },
    };
    return lines;
}
