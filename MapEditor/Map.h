#pragma once

#include <memory>
#include <string>
#include <vector>

#include "MapDataLayer.h"

// A map is a stack of layers that all share the same tile set.  Layers are
// drawn in order, so layer 0 is at the bottom.
class Map {
public:

    static constexpr int kMaxLayers = 9;

    std::string name;                                   // file name, for the title bar
    std::vector<std::unique_ptr<MapDataLayer>> layers;
    int currentLayer = 0;                               // the layer that is being edited

    Map() = default;
    Map(Map&&) = default;
    Map& operator=(Map&&) = default;

    int layerCount() const { return (int)layers.size(); }
    int getWidth() const { return layers.empty() ? 0 : layers[0]->getWidth(); }
    int getHeight() const { return layers.empty() ? 0 : layers[0]->getHeight(); }

    MapDataLayer* getLayer(int index) const {
        return (index >= 0 && index < layerCount()) ? layers[index].get() : nullptr;
    }

    MapDataLayer* current() const { return getLayer(currentLayer); }

    MapDataLayer* findLayer(const std::string& layerName) const {
        for (const auto& layer : layers) {
            if (layer->name == layerName) return layer.get();
        }
        return nullptr;
    }

    //MapDataLayer* findLayer(MapLayerRole role) const {
    //    for (const auto& layer : layers) {
    //        if (layer->role == role) return layer.get();
    //    }
    //    return nullptr;
    //}

    // Layer 0 is cleared with tile 0, every layer above it with tile 1
    // (the "transparent" block) so the layers underneath show through.
    MapDataLayer* addLayer(const std::string& layerName, TileSet* tileset, int w, int h) {
        const int fill = layers.empty() ? 0 : 1;
        auto layer = std::make_unique<MapDataLayer>(w, h, tileset, fill);
        layer->name = layerName;
        layer->m_Listener = m_Listener;
        layers.push_back(std::move(layer));
        return layers.back().get();
    }

    // Layer 0 can not be removed.
    bool removeLayer(int index) {
        if (index <= 0 || index >= layerCount()) {
            return false;
        }
        layers.erase(layers.begin() + index);
        // Keep editing the same layer if it was above the removed one,
        // otherwise (we removed the one being edited) drop down a layer, as the old editor did.
        if (currentLayer >= index) {
            currentLayer--;
        }
        if (currentLayer < 0) currentLayer = 0;
        return true;
    }

    // Resizes every layer, keeping what overlaps.
    void resizeAll(int w, int h) {
        for (auto& layer : layers) {
            layer->resize(w, h, layer->m_ClearValue);
        }
    }

    void setListener(ITileChangeListener* listener) {
        m_Listener = listener;
        for (auto& layer : layers) layer->m_Listener = listener;
    }

    // Base style accessors
    int getTileID(int x, int y, int layerIndex) const { return layers[layerIndex]->get(x, y); }
    void setTileID(int x, int y, int layerIndex, int tileID) { layers[layerIndex]->set(x, y, tileID); }

private:
    ITileChangeListener* m_Listener = nullptr;
};
