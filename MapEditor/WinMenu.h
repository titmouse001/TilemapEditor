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
    // commandEventType: user.code = EditorCommand
    // menuEventType:    user.code = 1 when a menu opens, 0 when it closes
    void create(SDL_Window* window, Uint32 commandEventType, Uint32 menuEventType);
    void setLayers(const std::vector<std::string>& names, int current);
    void setDrawMode(int command);      // one of CMD_EDIT_FILL ... CMD_EDIT_LINE_SOLID
    void setPatternChecked(bool checked);
    void setAnim(bool playing, int fps);
    void setHits(bool loaded, int mode);
#else
    inline void create(SDL_Window*, Uint32, Uint32) {}
    inline void setLayers(const std::vector<std::string>&, int) {}
    inline void setDrawMode(int) {}
    inline void setPatternChecked(bool) {}
    inline void setAnim(bool, int) {}
    inline void setHits(bool, int) {}
#endif
}
