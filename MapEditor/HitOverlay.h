#pragma once

#include <vector>

#include <SDL3/SDL.h>

// What the loaded hit map says about each art tile.  Display only.
struct HitOverlay {
    enum Mode { Off, Colours, Shaded };
    struct Mark {
        int tile = 1;                   // hit tile id, 1 = not marked
        SDL_Color colour = { 0, 0, 0, 0 };
        Uint8 shade = 128;              // alpha in Shaded mode, grows with the number
    };

    Mode mode = Off;
    std::vector<Mark> marks;            // indexed by art tile id

    bool isLoaded() const { return !marks.empty(); }

    const Mark* find(int id) const {
        return (id >= 0 && id < (int)marks.size() && marks[id].tile != 1) ? &marks[id] : nullptr;
    }
};
