#pragma once

#include <array>
#include <optional>
#include <string>

#include "Map.h"

// Reads Configuration.xml: one element per thing, with its settings as attributes.
//
//   <Data>
//     <Map   Width="128" Height="128" />
//     <Layer ID="8" Name="counterTemp" Role="Waypoints" Enabled="1" Locked="0" />
//   </Data>
//
// Anything left out keeps the default shown in the structs below.  This is not a general
// XML parser: it only understands this flat format.

struct TileConfig {
    std::string image = "blocks99-fs8.png";
    std::string baseImage;                      // optional second picture
    int width = 16;
    int height = 16;
};

struct FontConfig {
    std::string file = "GOTHIC.TTF";
    int size = 11;                              // numbers drawn on the map
    int uiSize = 16;
};

struct MapConfig {
    int width = 128;
    int height = 128;
    bool addLayers = false;                     // starting state of the New Map tick box
};

struct ViewConfig {
    int pickerScale = 2;
    int mapScale = 1;
    std::optional<int> mapScalePercent;         // overrides mapScale when present
    int wheelScrollTiles = 1;
};

struct LayerConfig {
    std::string name;                           // empty = no <Layer> line for this ID
    MapLayerRole role = MapLayerRole::Normal;
    bool enabled = true;
    bool locked = false;
};

class Config {
public:

    // Replaces all settings.  Returns false (leaving the defaults) if the file can't be read.
    // Problems inside the file are logged and the setting concerned keeps its default.
    bool load(const std::string& path);

    const TileConfig& tiles() const { return m_Tiles; }
    const FontConfig& font() const { return m_Font; }
    const MapConfig&  map() const { return m_Map; }
    const ViewConfig& view() const { return m_View; }

    // index is 0 based (ID - 1).  nullptr if that layer is not configured or not enabled.
    const LayerConfig* layer(int index) const;
    // The first enabled layer with this name, or nullptr.
    const LayerConfig* findLayer(const std::string& name) const;

private:
    void parseTag(const std::string& tag);

    TileConfig m_Tiles;
    FontConfig m_Font;
    MapConfig  m_Map;
    ViewConfig m_View;
    std::array<LayerConfig, Map::kMaxLayers> m_Layers;
};
