#pragma once

// Every action the editor can perform. Menu items, keyboard shortcuts and
// dialogs all end up as one of these and go through Manager::executeCommand().
enum EditorCommand {
    CMD_NONE = 0,

    CMD_FILE_NEW = 100,
    CMD_FILE_OPEN,
    CMD_FILE_SAVE,
    CMD_FILE_EXIT,

    CMD_EDIT_UNDO = 110,
    CMD_EDIT_FILL,
    CMD_EDIT_FILL_RANDOM,
    CMD_EDIT_DRAW,
    CMD_EDIT_DRAW_RANDOM,

    CMD_BRUSH_PICK = 120,
    CMD_BRUSH_SHUFFLE_LEFT,
    CMD_BRUSH_SHUFFLE_RIGHT,

    CMD_LAYER_ADD = 130,
    CMD_LAYER_REMOVE,
    CMD_LAYER_HIDE,
    CMD_LAYER_SHOW,
    CMD_LAYER_CLEAR,

    CMD_MAP_CLEAR = 140,
    CMD_MAP_RESIZE,
    CMD_MAP_FILL_EDGE,

    CMD_HELP_ABOUT = 150,

    CMD_LAYER_SELECT_BASE = 200      // + layer index (0..8)
};
