#pragma once

#include <cstdlib>
#include <random>
#include <vector>

#include "MapDataLayer.h"
#include "TileClipboard.h"

namespace EditTools {

    // Flood fill the connected area of identical tiles under (startX, startY).
    //
    // * 1x1 brush      : the area becomes that one tile.
    // * bigger brush   : the brush is repeated across the area as a pattern (aligned to the map grid).
    // * randomise=true : every cell gets a random tile taken from the brush.
    //
    // Unlike the old version this keeps track of the cells it has visited so
    // a pattern containing the tile being replaced can never loop forever.
    inline void floodFill(MapDataLayer& layer, int startX, int startY,
                          const TileClipboard& brush, bool randomise, std::mt19937& rng) {

        if (brush.empty() || !layer.inBounds(startX, startY)) {
            return;
        }

        const int oldId = layer.get(startX, startY);
        if (brush.width == 1 && brush.height == 1 && brush.tileIDs[0] == oldId) {
            return;     // nothing would change
        }

        const int w = layer.getWidth();
        const int h = layer.getHeight();
        std::vector<unsigned char> visited((size_t)w * h, 0);
        std::vector<int> stack;
        stack.push_back(startX + startY * w);
        visited[stack.back()] = 1;

        while (!stack.empty()) {
            const int index = stack.back();
            stack.pop_back();
            const int x = index % w;
            const int y = index / w;

            int newId;
            if (randomise) {
                newId = brush.tileIDs[rng() % brush.tileIDs.size()];
            }
            else {
                newId = brush.get(x % brush.width, y % brush.height);
            }
            if (newId >= 0) {
                layer.set(x, y, newId);
            }

            static const int dx[4] = { 1, 0, -1, 0 };
            static const int dy[4] = { 0, -1, 0, 1 };
            for (int d = 0; d < 4; ++d) {
                const int nx = x + dx[d];
                const int ny = y + dy[d];
                if (!layer.inBounds(nx, ny)) continue;
                const int ni = nx + ny * w;
                if (visited[ni]) continue;
                if (layer.get(nx, ny) != oldId) continue;
                visited[ni] = 1;
                stack.push_back(ni);
            }
        }
    }

    // Calls fn(x, y) for every cell on the line from (x0,y0) to (x1,y1), excluding the start cell.
    // Used so fast mouse movement does not leave gaps in a stroke.
    template <class Fn>
    void forEachCellOnLine(int x0, int y0, int x1, int y1, Fn fn) {
        int dx = std::abs(x1 - x0);
        int dy = -std::abs(y1 - y0);
        const int sx = x0 < x1 ? 1 : -1;
        const int sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        int x = x0, y = y0;
        while (x != x1 || y != y1) {
            const int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x += sx; }
            if (e2 <= dx) { err += dx; y += sy; }
            fn(x, y);
        }
    }
}
