#pragma once

#include "AnimPlayer.h"
#include "HitOverlay.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>

#include <SDL3/SDL.h>

#include "Map.h"
#include "TextRenderer.h"
#include "TileClipboard.h"
#include "ViewFrame.h"
#include "Waypoints.h"

// Draws the layers of a Map into a frame and converts between screen
// positions and map cells.
class MapView {

public:
    Map* m_Map = nullptr;
    std::unique_ptr<ViewFrame> m_Frame;

    const WaypointState* m_Waypoints = nullptr;
    const AnimPlayer* m_Anim = nullptr;      // set by Manager
    const HitOverlay* m_Hits = nullptr;      // set by Manager

    // cells (map coordinates) that are greyed out while a brush is being cut from the map
    SDL_Rect m_Highlight = { 0, 0, 0, 0 };
    bool m_HasHighlight = false;

    MapView(Map* map, int x, int y, int w, int h, bool scroll, float scale) : m_Map(map) {
        m_Frame = std::make_unique<ViewFrame>(SDL_FRect{ (float)x, (float)y, (float)w, (float)h }, scroll, scale);
    }

    float tilePixelsW() const { return tileSize().x * m_Frame->scale; }
    float tilePixelsH() const { return tileSize().y * m_Frame->scale; }

    // Whole tiles that fit in the frame.
    int viewCols() const { return std::max(1, (int)std::floor(m_Frame->area.w / tilePixelsW() + 0.001f)); }
    int viewRows() const { return std::max(1, (int)std::floor(m_Frame->area.h / tilePixelsH() + 0.001f)); }

    void clampScroll() {
        const int maxX = std::max(0, m_Map->getWidth() - viewCols());
        const int maxY = std::max(0, m_Map->getHeight() - viewRows());
        m_Frame->scrollOffset.x = std::clamp(m_Frame->scrollOffset.x, 0, maxX);
        m_Frame->scrollOffset.y = std::clamp(m_Frame->scrollOffset.y, 0, maxY);
    }

    void scroll(int dx, int dy) {
        m_Frame->scrollOffset.x += dx;
        m_Frame->scrollOffset.y += dy;
        clampScroll();
    }

    float getScale() const { return m_Frame->scale; }

    // Zoom, keeping the map cell under the screen point (ax, ay) under it.
    void setScale(float scale, float ax, float ay) {
        const SDL_Point anchorCell = screenToCell(ax, ay);
        m_Frame->scale = scale;
        // choose the scroll position that puts that same cell back under the point
        m_Frame->scrollOffset.x = anchorCell.x - (int)std::floor((ax - m_Frame->area.x) / tilePixelsW());
        m_Frame->scrollOffset.y = anchorCell.y - (int)std::floor((ay - m_Frame->area.y) / tilePixelsH());
        clampScroll();
    }

    // Screen position -> map cell (can be outside the map).
    SDL_Point screenToCell(float sx, float sy) const {
        return {
            (int)std::floor((sx - m_Frame->area.x) / tilePixelsW()) + m_Frame->scrollOffset.x,
            (int)std::floor((sy - m_Frame->area.y) / tilePixelsH()) + m_Frame->scrollOffset.y
        };
    }

    // Screen rectangle of a map cell.
    SDL_FRect cellToScreen(int cellX, int cellY) const {
        const float tw = tilePixelsW();
        const float th = tilePixelsH();
        const float rx = (float)(cellX - m_Frame->scrollOffset.x);
        const float ry = (float)(cellY - m_Frame->scrollOffset.y);
        const float x0 = std::floor(m_Frame->area.x + rx * tw);
        const float y0 = std::floor(m_Frame->area.y + ry * th);
        const float x1 = std::floor(m_Frame->area.x + (rx + 1) * tw);
        const float y1 = std::floor(m_Frame->area.y + (ry + 1) * th);
        return { x0, y0, x1 - x0, y1 - y0 };
    }

    void render(SDL_Renderer* renderer, TextRenderer& text) {
        if (!m_Map || m_Map->layers.empty()) return;

        const SDL_Rect clip = m_Frame->clipRect();
        SDL_SetRenderClipRect(renderer, &clip);

        // Collect waypoint positions
        std::map<int, SDL_FRect> waypoints;
        const int base = waypointBase();
        if (base > 0) {
            for (const auto& layer : m_Map->layers) {
              //  if (!layer->visible || layer->role != MapLayerRole::Waypoints) {
              //      continue;
              //  }
                if (!layer->visible || layer->name != "counterTemp") {
                    continue;
                }

                int x0, y0, x1, y1;
                visibleCellRange(x0, y0, x1, y1, *layer);
                for (const auto& entry : Waypoints::collect(*layer, base, x0, y0, x1, y1)) {
                    const SDL_Point cell = entry.second;
                    waypoints[entry.first] = cellToScreen(cell.x, cell.y);
                }
            }
        }

        for (const auto& layer : m_Map->layers) {
            if (!layer->visible) continue;
          //  if (layer->role == MapLayerRole::PathCounter) {
          //      renderPathCounterLayer(renderer, text, *layer);
          //  }
          //  else {

        //    if (layer->name == "PathCounter") continue;

                renderTileLayer(renderer, *layer);
           // }
        }

        if (m_Hits && m_Hits->mode != HitOverlay::Off) {
            renderHits(renderer);
        }

        // Draw the editor-only waypoint overlay once, above all map layers.
        if (!waypoints.empty()) {
            renderWaypoints(renderer, text, waypoints);
        }

        if (m_HasHighlight) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 128);
            for (int y = 0; y < m_Highlight.h; ++y) {
                for (int x = 0; x < m_Highlight.w; ++x) {
                    const SDL_FRect r = cellToScreen(m_Highlight.x + x, m_Highlight.y + y);
                    SDL_RenderFillRect(renderer, &r);
                }
            }
        }

        SDL_SetRenderClipRect(renderer, nullptr);
    }

    // Shows what a click would stamp.  (cellX, cellY) is the cell under the mouse; the
    // brush is centred on it.
    void renderBrush(SDL_Renderer* renderer, const TileClipboard& brush, int cellX, int cellY) {
        if (brush.empty() || !m_Map || m_Map->layers.empty()) return;

        const SDL_Rect clip = m_Frame->clipRect();
        SDL_SetRenderClipRect(renderer, &clip);

        TileSet* tileset = m_Map->layers[0]->m_TileSet;
        const int left = cellX - brush.width / 2;
        const int top = cellY - brush.height / 2;
        for (int j = 0; j < brush.height; ++j) {
            for (int i = 0; i < brush.width; ++i) {
                const int id = brush.tileIDs[i + (size_t)j * brush.width];
                if (id < 0) continue;
                const SDL_FRect dst = cellToScreen(left + i, top + j);
                drawTile(renderer, tileset, id, dst);
            }
        }

        SDL_SetRenderClipRect(renderer, nullptr);
    }

    // One tile drawn over a cell without touching the map (used for previews).
    void renderTileOverlay(SDL_Renderer* renderer, int id, int cellX, int cellY) {
        if (id < 0 || !m_Map || m_Map->layers.empty()) return;
        const SDL_Rect clip = m_Frame->clipRect();
        SDL_SetRenderClipRect(renderer, &clip);
        drawTile(renderer, m_Map->layers[0]->m_TileSet, id, cellToScreen(cellX, cellY));
        SDL_SetRenderClipRect(renderer, nullptr);
    }

    // The waypoint picked up in waypoint mode, shown under the mouse.
    void renderCarriedWaypoint(SDL_Renderer* renderer, TextRenderer& text, int number, int cellX, int cellY) {
        const SDL_Rect clip = m_Frame->clipRect();
        SDL_SetRenderClipRect(renderer, &clip);
        const SDL_FRect dst = cellToScreen(cellX, cellY);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 160);
        SDL_RenderFillRect(renderer, &dst);
        text.drawCentered(std::to_string(number + 1), dst);
        SDL_SetRenderClipRect(renderer, nullptr);
    }

private:

    SDL_Point tileSize() const {
        const TileSet* ts = (m_Map && !m_Map->layers.empty()) ? m_Map->layers[0]->m_TileSet : nullptr;
        return ts ? SDL_Point{ ts->m_TilePixelWidth, ts->m_TilePixelHeight } : SDL_Point{ 16, 16 };
    }

    int waypointBase() const { return (m_Waypoints && m_Waypoints->enabled()) ? m_Waypoints->baseValue : 0; }

    // Waypoint ids are drawn as the black block (tile 2), the numbered overlay goes on top later.
    void drawTile(SDL_Renderer* renderer, TileSet* tileset, int id, const SDL_FRect& dst) const {
        const int base = waypointBase();
        if (base > 0 && id >= base) {
            id = 2;  // solid black tile
        }
        tileset->renderTile(renderer, id, dst);
    }

    void visibleCellRange(int& x0, int& y0, int& x1, int& y1, const MapDataLayer& layer) const {
        x0 = m_Frame->scrollOffset.x;
        y0 = m_Frame->scrollOffset.y;
        x1 = std::min(layer.getWidth(), x0 + (int)std::ceil(m_Frame->area.w / tilePixelsW()) + 1);
        y1 = std::min(layer.getHeight(), y0 + (int)std::ceil(m_Frame->area.h / tilePixelsH()) + 1);
    }

    void renderTileLayer(SDL_Renderer* renderer, const MapDataLayer& layer) {
        int x0, y0, x1, y1;
        visibleCellRange(x0, y0, x1, y1, layer);

        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                const int id = layer.get(x, y);

                // Skip empty and 1=transparent cells.
                if (id < 0 || id == 1) continue;

                const int shown = m_Anim ? m_Anim->frame(id) : id;
                if (shown == 1) continue;

                const SDL_FRect dst = cellToScreen(x, y);
                drawTile(renderer, layer.m_TileSet, shown, dst);
            }
        }
    }

    // One mark per cell, from the topmost visible tile that has one.
    void renderHits(SDL_Renderer* renderer) {
        const MapDataLayer* base = m_Map->getLayer(0);
        if (!base) return;
        int x0, y0, x1, y1;
        visibleCellRange(x0, y0, x1, y1, *base);

        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                for (int i = m_Map->layerCount() - 1; i >= 0; --i) {
                    const MapDataLayer& layer = *m_Map->getLayer(i);
                    
                    //if (!layer.visible || layer.role == MapLayerRole::PathCounter) continue;

                    const int id = layer.get(x, y);
                    const HitOverlay::Mark* mark = m_Hits->find(m_Anim ? m_Anim->frame(id) : id);
                    if (!mark) continue;

                    const SDL_FRect dst = cellToScreen(x, y);
                    const Uint8 alpha = m_Hits->mode == HitOverlay::Shaded ? mark->shade : mark->colour.a;
                    SDL_SetRenderDrawColor(renderer, mark->colour.r, mark->colour.g, mark->colour.b, alpha);
                    SDL_RenderFillRect(renderer, &dst);
                    break;
                }
            }
        }
    }

    // Yellow lines between consecutive waypoints, then a numbered black box on every waypoint.
    void renderWaypoints(SDL_Renderer* renderer, TextRenderer& text, const std::map<int, SDL_FRect>& waypoints) {
        SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
        const SDL_FRect* previous = nullptr;
        int previousNumber = -2;
        for (const auto& entry : waypoints) {
            if (previous && previousNumber + 1 == entry.first) {
                SDL_RenderLine(renderer,
                    previous->x + previous->w * 0.5f, previous->y + previous->h * 0.5f,
                    entry.second.x + entry.second.w * 0.5f, entry.second.y + entry.second.h * 0.5f);
            }
            previous = &entry.second;
            previousNumber = entry.first;
        }

        for (const auto& entry : waypoints) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderFillRect(renderer, &entry.second);
            text.drawCentered(std::to_string(entry.first + 1), entry.second);
        }
    }

    // The path counter layer shows its numbers instead of tiles; id 1 (transparent) is left blank.
    //void renderPathCounterLayer(SDL_Renderer* renderer, TextRenderer& text, const MapDataLayer& layer) {
    //    int x0, y0, x1, y1;
    //    visibleCellRange(x0, y0, x1, y1, layer);

    //    for (int y = y0; y < y1; ++y) {
    //        for (int x = x0; x < x1; ++x) {
    //            const int id = layer.get(x, y);
    //            if (id == 1 || id < 0) continue;
    //            const SDL_FRect dst = cellToScreen(x, y);
    //            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    //            SDL_RenderFillRect(renderer, &dst);
    //            text.drawCentered(std::to_string(id), dst);
    //        }
    //    }
    //}
};
