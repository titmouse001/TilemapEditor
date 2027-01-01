#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "TileSet.h"
#include "DataTypes.h"

class MapDataLayer;

//enum class MapLayerRole {
//    Normal,
//    Waypoints,
////    PathCounter
//};

// Told about every tile that is about to change.
class ITileChangeListener {
public:
    virtual ~ITileChangeListener() = default;
    virtual void onTileChanged(MapDataLayer* layer, int cellIndex, int oldValue) = 0;
};

class MapDataLayer {

private:
    std::vector<int> tileIDs;
    int gridWidth = 0;
    int gridHeight = 0;

public:

    TileSet* m_TileSet = nullptr;
    ITileChangeListener* m_Listener = nullptr;

    std::string name;
  //  MapLayerRole role = MapLayerRole::Normal;
    bool logical = false;
    bool visible = true;
    bool locked = false;        // a locked layer silently refuses every edit (not saved in the .map file)
    int  m_ClearValue = 0;      // what "clear" fills this layer with (0 first layer, 1 = transparent block for the others)

    MapDataLayer(int w, int h, TileSet* tileset, int fillValue)
        : gridWidth(w), gridHeight(h), m_TileSet(tileset), m_ClearValue(fillValue) {
        tileIDs.assign((size_t)w * h, fillValue);
    }

    int getWidth() const { return gridWidth; }
    int getHeight() const { return gridHeight; }
    int getTileListSize() const { return (int)tileIDs.size(); }

    bool inBounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < gridWidth && y < gridHeight;
    }

    // Returns -1 for anything outside the layer.
    int get(int x, int y) const {
        return inBounds(x, y) ? tileIDs[x + (size_t)y * gridWidth] : -1;
    }

    uint32 getUnsafe(int x, int y) const {
        return tileIDs[x + (size_t)y * gridWidth];
    }

    // Writes are silently ignored outside the layer (which is what makes pasting a brush that
    // hangs over the edge of the map safe) and on a locked layer.  Undo, loading and resizing
    // bypass the lock because they are not drawing.
    void set(int x, int y, int tileID) {
        if (locked || !inBounds(x, y)) {
            return;
        }
        const int index = x + y * gridWidth;
        if (tileIDs[index] == tileID) {
            return;
        }
        if (m_Listener) {
            m_Listener->onTileChanged(this, index, tileIDs[index]);
        }
        tileIDs[index] = tileID;
    }

    // Used by undo: puts a value back without telling the listener.
    void setByIndexNoUndo(int index, int tileID) {
        if (index >= 0 && index < (int)tileIDs.size()) {
            tileIDs[index] = tileID;
        }
    }

    void fill(int value) {
        for (int y = 0; y < gridHeight; ++y) {
            for (int x = 0; x < gridWidth; ++x) {
                set(x, y, value);
            }
        }
    }

    void fillRect(int x, int y, int w, int h, int value) {
        for (int j = 0; j < h; ++j) {
            for (int i = 0; i < w; ++i) {
                set(x + i, y + j, value);
            }
        }
    }

    // One tile thick border round the edge of the layer.
    void fillEdge(int value) {
        fillRect(0, 0, gridWidth, 1, value);
        fillRect(0, gridHeight - 1, gridWidth, 1, value);
        fillRect(0, 0, 1, gridHeight, value);
        fillRect(gridWidth - 1, 0, 1, gridHeight, value);
    }

    // Change the size of the layer keeping whatever overlaps. New area is
    // filled with 'fillValue'.  (Not undoable.)
    void resize(int w, int h, int fillValue) {
        std::vector<int> resized((size_t)w * h, fillValue);
        const int copyW = std::min(w, gridWidth);
        const int copyH = std::min(h, gridHeight);
        for (int y = 0; y < copyH; ++y) {
            for (int x = 0; x < copyW; ++x) {
                resized[x + (size_t)y * w] = tileIDs[x + (size_t)y * gridWidth];
            }
        }
        tileIDs.swap(resized);
        gridWidth = w;
        gridHeight = h;
    }

    const std::vector<int>& data() const { return tileIDs; }
};
