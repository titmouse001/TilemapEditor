#pragma once

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <string>
#include <vector>

#include "Tile.h"

// A tile set is built from the tile image followed by the generated sheets
// (numbers and arrows).  Each is cut up into a grid of tiles and the tile ids
// simply carry on counting from one into the next.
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

        const bool ok = addSurface(renderer, surface, path);
        SDL_DestroySurface(surface);
        return ok;
    }

    // Append generated tiles numbered 'from' to 'to', 16 to a row.
    bool addNumbers(SDL_Renderer* renderer, int from, int to, bool showPlus,
                    SDL_Color colour, SDL_Color background) {
        const int count = to - from + 1;
        if (count <= 0) {
            return false;
        }
        auto label = [showPlus](int n) {
            return (showPlus && n > 0 ? "+" : "") + std::to_string(n);
        };
        // One size for the whole set: the biggest that fits its longest label.
        size_t longest = 1;
        for (int n = from; n <= to; ++n) {
            longest = std::max(longest, label(n).size());
        }
        const int textW = (int)longest * 4 - 1;
        const int scale = std::max(1, std::min((m_TilePixelWidth - 2) / textW, (m_TilePixelHeight - 2) / 5));

        return addGenerated(renderer, count, background, [&](SDL_Surface* surface, const SDL_Rect& cell, int i) {
            drawLabel(surface, cell, label(from + i), scale,
                      SDL_MapSurfaceRGBA(surface, colour.r, colour.g, colour.b, colour.a));
        });
    }

    // Append 'arrows' tiles turning evenly through 360 degrees, then 'blanks' empty ones.
    bool addArrows(SDL_Renderer* renderer, int arrows, int blanks, int start, bool clockwise,
                   SDL_Color colour, SDL_Color background) {
        return addGenerated(renderer, arrows + blanks, background, [&](SDL_Surface* surface, const SDL_Rect& cell, int i) {
            if (i < arrows) {
                const float turn = i * 360.0f / arrows;
                drawArrow(surface, cell, start + (clockwise ? turn : -turn), colour, background);
            }
        });
    }

private:

    // Make a sheet of 'count' tiles, 16 to a row, let 'draw' paint each one, then add it.
    template <typename Draw>
    bool addGenerated(SDL_Renderer* renderer, int count, SDL_Color background, Draw draw) {
        if (count <= 0) {
            return false;
        }
        const int cols = std::min(count, 16);
        const int rows = (count + cols - 1) / cols;
        SDL_Surface* surface = SDL_CreateSurface(cols * m_TilePixelWidth, rows * m_TilePixelHeight,
                                                 SDL_PIXELFORMAT_RGBA32);
        if (!surface) {
            SDL_Log("Couldn't create generated tiles: %s", SDL_GetError());
            return false;
        }
        for (int i = 0; i < count; ++i) {
            const SDL_Rect cell = { (i % cols) * m_TilePixelWidth, (i / cols) * m_TilePixelHeight,
                                    m_TilePixelWidth, m_TilePixelHeight };
            SDL_FillSurfaceRect(surface, &cell, SDL_MapSurfaceRGBA(surface,
                                background.r, background.g, background.b, background.a));
            SDL_SetSurfaceClipRect(surface, &cell);     // never spill into the next tile
            draw(surface, cell, i);
            SDL_SetSurfaceClipRect(surface, nullptr);
        }
        // The last row may be only partly used: add just the real tiles.
        const bool ok = addSurface(renderer, surface, "generated tiles", count);
        SDL_DestroySurface(surface);
        return ok;
    }

    // An arrow pointing 'degrees' clockwise from up, with smoothed edges.
    static void drawArrow(SDL_Surface* surface, const SDL_Rect& cell, float degrees,
                          SDL_Color colour, SDL_Color background) {
        const float radians = degrees * SDL_PI_F / 180.0f;
        const float s = SDL_sinf(radians);
        const float c = SDL_cosf(radians);
        constexpr int kSamples = 4;                     // per pixel, each way

        for (int py = 0; py < cell.h; ++py) {
            for (int px = 0; px < cell.w; ++px) {
                int hits = 0;
                for (int j = 0; j < kSamples; ++j) {
                    for (int i = 0; i < kSamples; ++i) {
                        // position in the tile, -1..1 with y up
                        const float x = (px + (i + 0.5f) / kSamples) * 2.0f / cell.w - 1.0f;
                        const float y = 1.0f - (py + (j + 0.5f) / kSamples) * 2.0f / cell.h;
                        const float along = x * s + y * c;
                        const float across = SDL_fabsf(x * c - y * s);
                        const bool head = along >= 0.0f && along <= 0.9f && across <= (0.9f - along) * 0.7f;
                        const bool shaft = along >= -0.85f && along < 0.0f && across <= 0.16f;
                        if (head || shaft) ++hits;
                    }
                }
                if (hits == 0) continue;
                const float t = hits / float(kSamples * kSamples);
                auto mix = [t](Uint8 from, Uint8 to) { return (Uint8)(from + (to - from) * t + 0.5f); };
                SDL_WriteSurfacePixel(surface, cell.x + px, cell.y + py,
                                      mix(background.r, colour.r), mix(background.g, colour.g),
                                      mix(background.b, colour.b), mix(background.a, colour.a));
            }
        }
    }

    // A tiny built in 3x5 pixel font, so the digits stay sharp on small tiles.
    static void drawLabel(SDL_Surface* surface, const SDL_Rect& cell, const std::string& text,
                          int scale, Uint32 colour) {
        // 15 bits per glyph, top row first: 0-9, then '-' and '+'
        static constexpr Uint16 kGlyphs[12] = {
            075557, 026227, 071747, 071717, 055711, 074717,
            074757, 071111, 075757, 075717, 000700, 002720
        };
        const int width = ((int)text.size() * 4 - 1) * scale;
        int x = cell.x + (cell.w - width) / 2;
        const int y = cell.y + (cell.h - 5 * scale) / 2;
        for (char c : text) {
            const Uint16 glyph = kGlyphs[c == '-' ? 10 : c == '+' ? 11 : c - '0'];
            for (int bit = 0; bit < 15; ++bit) {
                if (glyph & (1 << (14 - bit))) {
                    const SDL_Rect dot = { x + (bit % 3) * scale, y + (bit / 3) * scale, scale, scale };
                    SDL_FillSurfaceRect(surface, &dot, colour);
                }
            }
            x += 4 * scale;
        }
    }

    // Cut a surface into tiles.  The caller still owns the surface.
    bool addSurface(SDL_Renderer* renderer, SDL_Surface* surface, const std::string& path,
                    int maxTiles = -1) {          // -1 = every cell
        const int cols = surface->w / m_TilePixelWidth;
        const int rows = surface->h / m_TilePixelHeight;
        SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);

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
                if (maxTiles >= 0 && y * cols + x >= maxTiles) break;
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

public:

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
