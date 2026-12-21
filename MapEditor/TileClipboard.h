#pragma once

#include <algorithm>
#include <random>
#include <vector>

#include "MapDataLayer.h"

// A "brush": a small rectangle of tile ids that is stamped onto the map.
// Negative ids mean "empty cell, leave the map alone".
class TileClipboard {
public:
    int width = 0, height = 0;
    std::vector<int> tileIDs;

    bool empty() const {
        return width <= 0 || height <= 0 || tileIDs.size() < (size_t)width * height;
    }

    void clear() {
        width = height = 0;
        tileIDs.clear();
    }

    int get(int x, int y) const {
        if (x < 0 || y < 0 || x >= width || y >= height) return -1;
        return tileIDs[x + (size_t)y * width];
    }

    // The brush as a repeating mask laid over the whole map: the tile the mask has at map cell (x, y).
    // Aligned to the map grid, like the pattern flood fill, so strokes line up with each other.
    int sample(int x, int y) const {
        if (empty()) return -1;
        int sx = x % width;  if (sx < 0) sx += width;
        int sy = y % height; if (sy < 0) sy += height;
        return tileIDs[sx + (size_t)sy * width];
    }

    template <class RNG>
    int sampleRandom(RNG& rng) const {
        return empty() ? -1 : tileIDs[rng() % tileIDs.size()];
    }

    void setSingle(int id) {
        width = height = 1;
        tileIDs.assign(1, id);
    }

    void copyFromMapLayer(const MapDataLayer& layer, int x, int y, int w, int h) {
        width = w;
        height = h;
        tileIDs.assign((size_t)w * h, -1);
        for (int j = 0; j < h; ++j) {
            for (int i = 0; i < w; ++i) {
                tileIDs[i + (size_t)j * w] = layer.get(x + i, y + j);
            }
        }
    }

    // Stamp with the top left of the brush at (x, y).
    void pasteToMapLayer(MapDataLayer& layer, int x, int y) const {
        if (empty()) return;
        for (int j = 0; j < height; ++j) {
            for (int i = 0; i < width; ++i) {
                const int id = tileIDs[i + (size_t)j * width];
                if (id >= 0) {
                    layer.set(x + i, y + j, id);     // set() ignores anything off the map
                }
            }
        }
    }

    // Stamp with the brush centred on (cx, cy) - this is how the old editor placed brushes.
    void pasteCentered(MapDataLayer& layer, int cx, int cy) const {
        pasteToMapLayer(layer, cx - width / 2, cy - height / 2);
    }

    template <class RNG>
    void shuffle(RNG& rng) {
        if (!empty()) {
            std::shuffle(tileIDs.begin(), tileIDs.end(), rng);
        }
    }

    void increment(int amount) {
        for (int& id : tileIDs) {
            if (id >= 0) id += amount;
        }
    }
};
