#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "Map.h"

// Reads Configuration.xml: one element per thing, with its settings as attributes.
//
//   <Data>
//     <Map   Width="128" Height="128" />
//     <Layer ID="8" Name="WayPoints  " Enabled="1" Locked="0" />
//   </Data>
//
// Anything left out keeps the default shown in the structs below.  This is not a general
// XML parser: it only understands this flat format.

struct TileConfig {
    std::string image = "blocks99-fs8.png";
    int width = 16;
    int height = 16;
};

// One generated set of tiles (numbers or arrows), appended after the tile images.
struct NumberConfig {
    std::string name;                           // lets <HitMap> refer to this set
    int from = 1;
    int to = 10;
    bool showPlus = false;                      // label positive numbers "+n"
    int arrows = 0;                             // > 0 makes this an arrow set
    int blanks = 0;                             // empty tiles after the arrows
    int start = 0;                              // heading of the first arrow, degrees clockwise from up
    bool clockwise = true;
    SDL_Color colour = { 255, 255, 255, 255 };
    SDL_Color background = { 0, 0, 0, 255 };
};

// File > New Hit Map.  A fill is "Empty" or "SetName:value", e.g. "Anim:0".
struct HitMapConfig {
    std::string file = "HitMap.map";
    std::string tileLayer = "Tiles";
    std::string hitLayer = "Hit";
    std::string animLayer = "Anim";
    std::string hitFill = "Empty";
    std::string animFill = "Empty";           // tile 1, as old hit maps
};

struct AnimConfig {
    int frameRate = 8;
    int zeroId = -1;                            // -1 = work it out when a hit map is loaded
};

// Drag the map to scroll it: hold Key and drag with Button.
struct PanConfig {
    std::string key = "Ctrl";                   // Ctrl, Shift, Alt or None
    std::string button = "Right";               // Right, Middle or Left
};

// Shaded hit view: alpha of the lowest and highest number in a set.
struct HitViewConfig {
    int alphaMin = 60;
    int alphaMax = 200;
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
 //   MapLayerRole role = MapLayerRole::Normal;
    bool enabled = true;
    bool locked = false;
    bool logical = false;
};

class Config {
public:

    // Replaces all settings.  Returns false (leaving the defaults) if the file can't be read.
    // Problems inside the file are logged and the setting concerned keeps its default.
    bool load(const std::string& path);

    const TileConfig& tiles() const { return m_Tiles; }
    const std::vector<NumberConfig>& numbers() const { return m_Numbers; }
    const HitMapConfig& hitMap() const { return m_HitMap; }
    const AnimConfig& anim() const { return m_Anim; }
    const PanConfig& pan() const { return m_Pan; }
    const HitViewConfig& hitView() const { return m_HitView; }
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
    std::vector<NumberConfig> m_Numbers;        // in file order
    HitMapConfig m_HitMap;
    AnimConfig m_Anim;
    PanConfig m_Pan;
    HitViewConfig m_HitView;
    FontConfig m_Font;
    MapConfig  m_Map;
    ViewConfig m_View;
    std::array<LayerConfig, Map::kMaxLayers> m_Layers;
};
