#pragma once

// Every action the editor can perform. Menu items, keyboard shortcuts and
// dialogs all end up as one of these and go through Manager::executeCommand().
// Frame rates offered in the Anim menu.
inline constexpr int kAnimRates[] = { 2, 4, 6, 8, 12, 16, 25, 30 };
inline constexpr int kAnimRateCount = 8;

enum EditorCommand {
    CMD_NONE = 0,

    CMD_FILE_NEW = 100,
    CMD_FILE_OPEN,
    CMD_FILE_SAVE,
    CMD_FILE_EXIT,
    CMD_FILE_NEW_HITMAP,

    CMD_EDIT_UNDO = 110,
    CMD_EDIT_FILL,
    CMD_EDIT_FILL_RANDOM,
    CMD_EDIT_DRAW,
    CMD_EDIT_DRAW_RANDOM,
    CMD_EDIT_LINE_JOINED,       // straight line, brushes chained end to end
    CMD_EDIT_LINE_SOLID,        // straight line, brush stamped on every cell (overlapping)
    CMD_EDIT_WAYPOINTS,         // draw mode: click / drag waypoints (keep with the modes above)
    CMD_EDIT_PATTERN,           // toggle: brush is used as a repeating tile mask
    CMD_EDIT_PATH_COUNTER,      // build the path counter from the waypoints

    CMD_BRUSH_PICK = 120,
    CMD_BRUSH_SHUFFLE_LEFT,
    CMD_BRUSH_SHUFFLE_RIGHT,

    CMD_LAYER_ADD = 130,
    CMD_LAYER_REMOVE,
    CMD_LAYER_HIDE,
    CMD_LAYER_SHOW,
    CMD_LAYER_CLEAR,            // clears only the current layer
    CMD_LAYER_LOCK,
    CMD_LAYER_UNLOCK,

    CMD_MAP_CLEAR = 140,
    CMD_MAP_RESIZE,
    CMD_MAP_FILL_EDGE,

    CMD_HELP_ABOUT = 150,
    CMD_HELP_HELP,              // help window

    CMD_VIEW_ZOOM_IN = 160,
    CMD_VIEW_ZOOM_OUT,
    CMD_VIEW_ZOOM_RESET,

    CMD_ANIM_LOAD = 170,
    CMD_ANIM_PLAY,              // toggle play / stop
    CMD_ANIM_FASTER,
    CMD_ANIM_SLOWER,
    CMD_HITS_OFF,               // these three must stay together and in this order
    CMD_HITS_COLOURS,
    CMD_HITS_SHADED,
    CMD_ANIM_RATE_BASE = 180,   // + index into kAnimRates

    CMD_LAYER_SELECT_BASE = 200      // + layer index (0..8)
};
