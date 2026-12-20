#pragma once

#include <string>
#include <vector>

#include <SDL3/SDL.h>

// The native Windows menu bar.  Menu clicks are turned into SDL events
// (type 'commandEventType', user.code = EditorCommand) so they are handled on
// the normal event path.  On other platforms this does nothing and every
// command is still reachable with keyboard shortcuts.
namespace WinMenu {

#ifdef _WIN32
    void create(SDL_Window* window, Uint32 commandEventType);
    void setLayers(const std::vector<std::string>& names, int current);
    void setDrawMode(int command);      // one of CMD_EDIT_FILL / FILL_RANDOM / DRAW / DRAW_RANDOM
#else
    inline void create(SDL_Window*, Uint32) {}
    inline void setLayers(const std::vector<std::string>&, int) {}
    inline void setDrawMode(int) {}
#endif
}
