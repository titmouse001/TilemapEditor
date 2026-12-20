#pragma once

#include <SDL3/SDL.h>

// One tile of a TileSet. Just UV data: which atlas texture it lives in and
// which grid cell of that atlas it occupies.
class Tile {
public:

    int m_Id;
    int m_Atlas;        // index into TileSet::m_Atlases
    int m_GridX;
    int m_GridY;
    int m_Width;
    int m_Height;

    Tile(int gx, int gy, int w, int h, int id, int atlas = 0)
        : m_Id(id), m_Atlas(atlas), m_GridX(gx), m_GridY(gy), m_Width(w), m_Height(h) {
    }

    SDL_FRect getSrcRect() const {
        return { m_GridX * (float)m_Width, m_GridY * (float)m_Height, (float)m_Width, (float)m_Height };
    }
};
