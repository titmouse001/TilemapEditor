#pragma once

#include <algorithm>
#include <cmath>
#include <memory>

#include "TileSet.h"
#include "TileClipboard.h"
#include "ViewFrame.h"

// The tile picker.  Tiles flow left to right and wrap at the width of the frame
// (so dragging the splitter re-flows them, like the old editor).  Drag a
// rectangle with the left or right mouse button to load the left or right brush.
class TilesetView {

public:
    TileSet* m_TileSet;
    std::unique_ptr<ViewFrame> m_Frame;

    SDL_Point m_Start = { 0, 0 };           // where the current drag began (tile grid cell)

    // The last picked area for each brush, in picker cells.  w == 0 means "none".
    SDL_Rect m_SelectionLeft = { 0, 0, 0, 0 };
    SDL_Rect m_SelectionRight = { 0, 0, 0, 0 };

    TilesetView(TileSet* ts, int x, int y, int w, int h, bool scroll, float scale) : m_TileSet(ts) {
        m_Frame = std::make_unique<ViewFrame>(SDL_FRect{ (float)x, (float)y, (float)w, (float)h }, scroll, scale);
        relayout();
    }

    float tilePixelsW() const { return m_TileSet->m_TilePixelWidth * m_Frame->scale; }
    float tilePixelsH() const { return m_TileSet->m_TilePixelHeight * m_Frame->scale; }

    int columns() const { return m_Columns; }
    int rows() const { return m_Rows; }
    int visibleRows() const { return std::max(1, (int)std::floor(m_Frame->area.h / tilePixelsH() + 0.001f)); }

    // Call after the frame size or scale changed.
    void relayout() {
        const int cols = std::max(1, (int)std::floor(m_Frame->area.w / tilePixelsW() + 0.001f));
        if (cols != m_Columns) {
            m_Columns = cols;
            m_SelectionLeft = m_SelectionRight = { 0, 0, 0, 0 };    // the grid changed under the selection
        }
        const int count = m_TileSet->getTileCount();
        m_Rows = std::max(1, (count + m_Columns - 1) / m_Columns);
        clampScroll();
    }

    void clampScroll() {
        m_Frame->scrollOffset.x = 0;
        m_Frame->scrollOffset.y = std::clamp(m_Frame->scrollOffset.y, 0, std::max(0, m_Rows - visibleRows()));
    }

    void scroll(int dy) {
        m_Frame->scrollOffset.y += dy;
        clampScroll();
    }

    void clearSelection(bool right) {
        (right ? m_SelectionRight : m_SelectionLeft) = { 0, 0, 0, 0 };
    }

    void render(SDL_Renderer* renderer) {
        const SDL_Rect clip = m_Frame->clipRect();
        SDL_SetRenderClipRect(renderer, &clip);

        const SDL_FRect& area = m_Frame->area;
        const float th = tilePixelsH();
        const int count = m_TileSet->getTileCount();
        const int firstRow = m_Frame->scrollOffset.y;
        const int lastRow = std::min(m_Rows, firstRow + (int)std::ceil(area.h / th) + 1);

        for (int row = firstRow; row < lastRow; ++row) {
            for (int col = 0; col < m_Columns; ++col) {
                const int id = row * m_Columns + col;
                if (id >= count) break;
                m_TileSet->renderTile(renderer, id, cellRect(col, row));
            }
        }

        // picker window: highlight left & right selections
        drawSelection(renderer, m_SelectionLeft, 255, 255, 0);
        drawSelection(renderer, m_SelectionRight, 0, 220, 255);

        SDL_SetRenderClipRect(renderer, nullptr);
     // m_Frame->renderBorder(renderer);
    }

    void beginMarkingArea(int mouseX, int mouseY) {
        m_Start = screenToTileCoords(mouseX, mouseY);
    }

    // Fills 'clipboard' with the tiles between where the drag started and the mouse.
    void updateMarkingArea(int mouseX, int mouseY, TileClipboard* clipboard, bool rightButton = false) {
        const SDL_Point p = screenToTileCoords(mouseX, mouseY);

        const int startX = std::min(m_Start.x, p.x);
        const int startY = std::min(m_Start.y, p.y);
        const int dx = std::abs(p.x - m_Start.x) + 1;
        const int dy = std::abs(p.y - m_Start.y) + 1;

        const int count = m_TileSet->getTileCount();
        clipboard->width = dx;
        clipboard->height = dy;
        clipboard->tileIDs.assign((size_t)dx * dy, -1);

        for (int y = 0; y < dy; ++y) {
            for (int x = 0; x < dx; ++x) {
                const int index = (startY + y) * m_Columns + (startX + x);
                if (index >= 0 && index < count) {
                    clipboard->tileIDs[x + (size_t)y * dx] = index;     // cells past the last tile stay empty
                }
            }
        }

        (rightButton ? m_SelectionRight : m_SelectionLeft) = { startX, startY, dx, dy };
    }

    // Screen position -> picker cell, kept inside the grid.
    SDL_Point screenToTileCoords(int x, int y) const {
        const int col = (int)std::floor((x - m_Frame->area.x) / tilePixelsW());
        const int row = (int)std::floor((y - m_Frame->area.y) / tilePixelsH()) + m_Frame->scrollOffset.y;
        return { std::clamp(col, 0, m_Columns - 1), std::clamp(row, 0, m_Rows - 1) };
    }

private:

    int m_Columns = 1;
    int m_Rows = 1;

    SDL_FRect cellRect(int col, int row) const {
        const float tw = tilePixelsW();
        const float th = tilePixelsH();
        const float x0 = std::floor(m_Frame->area.x + col * tw);
        const float y0 = std::floor(m_Frame->area.y + (row - m_Frame->scrollOffset.y) * th);
        const float x1 = std::floor(m_Frame->area.x + (col + 1) * tw);
        const float y1 = std::floor(m_Frame->area.y + (row + 1 - m_Frame->scrollOffset.y) * th);
        return { x0, y0, x1 - x0, y1 - y0 };
    }

    void drawSelection(SDL_Renderer* renderer, const SDL_Rect& sel, Uint8 r, Uint8 g, Uint8 b) const {
        if (sel.w <= 0 || sel.h <= 0) return;
        const SDL_FRect a = cellRect(sel.x, sel.y);
        const SDL_FRect z = cellRect(sel.x + sel.w - 1, sel.y + sel.h - 1);
        const SDL_FRect box = { a.x, a.y, z.x + z.w - a.x, z.y + z.h - a.y };
        SDL_SetRenderDrawColor(renderer, r, g, b, 64);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, r, g, b, 200);
        SDL_RenderRect(renderer, &box);
    }
};
