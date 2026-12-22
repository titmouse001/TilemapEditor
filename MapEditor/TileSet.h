#pragma once

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <string>
#include <vector>

#include "Tile.h"

// A tile set is built from one or more images (old editor called these
// "TileImages" and "BaseImages").  Every image is cut up into a grid of
// tiles and the tile ids simply carry on counting from one image into the
// next, exactly like the old ImageManager did.
class TileSet {
public:

    struct TileAtlas {
        SDL_Texture* texture = nullptr;
        int cols = 0;
        int rows = 0;
        int firstId = 0;
    };

    std::vector<TileAtlas> m_Atlases;       // one texture per source image
    std::vector<Tile> m_Tiles;              // UV data for every tile, indexed by tile id

    int m_TilePixelWidth = 0;
    int m_TilePixelHeight = 0;
    int m_TileCols = 0;                     // columns in the FIRST image (the natural picker width)
    int m_TileRows = 0;

    TileSet(int tileW, int tileH)
        : m_TilePixelWidth(tileW), m_TilePixelHeight(tileH) {
    }

    TileSet(SDL_Renderer* renderer, const std::string& path, int tileW, int tileH)
        : m_TilePixelWidth(tileW), m_TilePixelHeight(tileH) {
        addImage(renderer, path);
    }

    TileSet(const TileSet&) = delete;
    TileSet& operator=(const TileSet&) = delete;

    ~TileSet() {
        for (auto& atlas : m_Atlases) {
            if (atlas.texture) {
                SDL_DestroyTexture(atlas.texture);
            }
        }
    }

    // Slice another image into tiles, appending them to the end of the set.
    bool addImage(SDL_Renderer* renderer, const std::string& path) {
        SDL_Surface* surface = IMG_Load(path.c_str());
        if (!surface) {
            SDL_Log("Failed to load tile image '%s': %s", path.c_str(), SDL_GetError());
            return false;
        }

        const int cols = surface->w / m_TilePixelWidth;
        const int rows = surface->h / m_TilePixelHeight;
        SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);

        if (!texture || cols <= 0 || rows <= 0) {
            SDL_Log("Tile image '%s' is unusable (%d x %d tiles)", path.c_str(), cols, rows);
            if (texture) {
                SDL_DestroyTexture(texture);
            }
            return false;
        }

        // Pixel art: never blur it when it is drawn scaled.
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

        TileAtlas atlas;
        atlas.texture = texture;
        atlas.cols = cols;
        atlas.rows = rows;
        atlas.firstId = (int)m_Tiles.size();
        const int atlasIndex = (int)m_Atlases.size();
        m_Atlases.push_back(atlas);

        m_Tiles.reserve(m_Tiles.size() + (size_t)cols * rows);
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < cols; ++x) {
                const int id = (int)m_Tiles.size();
                m_Tiles.emplace_back(x, y, m_TilePixelWidth, m_TilePixelHeight, id, atlasIndex);
            }
        }

        if (atlasIndex == 0) {
            m_TileCols = cols;
            m_TileRows = rows;
        }
        return true;
    }

    bool isLoaded() const { return !m_Tiles.empty(); }
    int getTileCount() const { return (int)m_Tiles.size(); }

    // Draw one tile. Out of range ids fall back to tile 0 (as the old editor did).
    void renderTile(SDL_Renderer* renderer, int id, const SDL_FRect& dst) const {
        if (m_Tiles.empty() || id < 0) {
            return;
        }
        if (id >= (int)m_Tiles.size()) {
            id = 0;
        }
        const Tile& tile = m_Tiles[id];
        const SDL_FRect src = tile.getSrcRect();
        SDL_RenderTexture(renderer, m_Atlases[tile.m_Atlas].texture, &src, &dst);
    }
    void renderTileUnsafe(SDL_Renderer* renderer, int id, const SDL_FRect& dst) const {
        //if (m_Tiles.empty() || id < 0) {
        //    return;
        //}
        //if (id >= (int)m_Tiles.size()) {
        //    id = 0;
        //}
        const Tile& tile = m_Tiles[id];
        const SDL_FRect& src = tile.getSrcRect();
        SDL_RenderTexture(renderer, m_Atlases[tile.m_Atlas].texture, &src, &dst);
    }
};
