#include "Config.h"

#include <SDL3/SDL.h>
#include <charconv>
#include <map>

namespace {

    std::string readWholeFile(const std::string& path) {
        size_t size = 0;
        void* data = SDL_LoadFile(path.c_str(), &size);
        if (!data) {
            return std::string();
        }
        std::string text((const char*)data, size);
        SDL_free(data);

        // Be forgiving about editors that save as UTF-16 (little endian) or add a UTF-8 BOM.
        if (text.size() >= 2 && (unsigned char)text[0] == 0xFF && (unsigned char)text[1] == 0xFE) {
            std::string narrowed;
            for (size_t i = 2; i < text.size(); i += 2) {
                narrowed.push_back(text[i]);
            }
            text.swap(narrowed);
        }
        else if (text.size() >= 3 && (unsigned char)text[0] == 0xEF
                                  && (unsigned char)text[1] == 0xBB
                                  && (unsigned char)text[2] == 0xBF) {
            text.erase(0, 3);
        }
        return text;
    }

    std::string stripComments(std::string text) {
        size_t start;
        while ((start = text.find("<!--")) != std::string::npos) {
            const size_t end = text.find("-->", start + 4);
            if (end == std::string::npos) {
                text.erase(start);
                break;
            }
            text.erase(start, end + 3 - start);
        }
        return text;
    }

    void replaceAll(std::string& s, const std::string& from, const std::string& to) {
        size_t pos = 0;
        while ((pos = s.find(from, pos)) != std::string::npos) {
            s.replace(pos, from.size(), to);
            pos += to.size();
        }
    }

    std::string decodeEntities(std::string s) {
        replaceAll(s, "&lt;", "<");
        replaceAll(s, "&gt;", ">");
        replaceAll(s, "&quot;", "\"");
        replaceAll(s, "&apos;", "'");
        replaceAll(s, "&amp;", "&");
        return s;
    }

    bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

    // Position of the '>' that closes the tag, skipping any inside quoted values.
    size_t findTagEnd(const std::string& text, size_t pos) {
        char quote = 0;
        for (size_t i = pos + 1; i < text.size(); ++i) {
            const char c = text[i];
            if (quote) {
                if (c == quote) quote = 0;
            }
            else if (c == '"' || c == '\'') {
                quote = c;
            }
            else if (c == '>') {
                return i;
            }
        }
        return std::string::npos;
    }

    // The attributes of one element.  Each read() removes what it used, so whatever is
    // left at the end is something we don't know about (usually a spelling mistake).
    class Attributes {
    public:
        explicit Attributes(const std::string& element) : m_Element(element) {}

        bool add(const std::string& key, const std::string& value) {
            return m_Values.emplace(key, value).second;     // false = given twice
        }

        void read(const char* key, std::string& out) {
            const auto it = m_Values.find(key);
            if (it == m_Values.end()) return;
            out = it->second;
            m_Values.erase(it);
        }

        void read(const char* key, int& out) {
            std::string text;
            read(key, text);
            if (text.empty()) return;
            int value = 0;
            const char* end = text.data() + text.size();
            const auto result = std::from_chars(text.data(), end, value);
            if (result.ec != std::errc() || result.ptr != end) {
                SDL_Log("Config: <%s> %s=\"%s\" is not a whole number", m_Element.c_str(), key, text.c_str());
                return;
            }
            out = value;
        }

        void read(const char* key, std::optional<int>& out) {
            constexpr int kUnset = -1;
            int value = kUnset;
            read(key, value);
            if (value != kUnset) out = value;
        }

        void read(const char* key, bool& out) {
            int value = out ? 1 : 0;
            read(key, value);
            out = value != 0;
        }

        //void read(const char* key, MapLayerRole& out) {
        //    std::string text;
        //    read(key, text);
        //    if (text.empty()) return;
        //    if (text == "Waypoints")        out = MapLayerRole::Waypoints;
        ////    else if (text == "PathCounter") out = MapLayerRole::PathCounter;
        // //   else SDL_Log("Config: unknown %s=\"%s\" (use Waypoints or PathCounter)", key, text.c_str());
        //}

        // "#RRGGBB" or "#RRGGBBAA"
        void read(const char* key, SDL_Color& out) {
            std::string text;
            read(key, text);
            if (text.empty()) return;
            Uint32 value = 0;
            const char* end = text.data() + text.size();
            const bool sized = (text.size() == 7 || text.size() == 9) && text[0] == '#';
            const auto result = std::from_chars(text.data() + (sized ? 1 : 0), end, value, 16);
            if (!sized || result.ec != std::errc() || result.ptr != end) {
                SDL_Log("Config: <%s> %s=\"%s\" is not a colour (#RRGGBB or #RRGGBBAA)", m_Element.c_str(), key, text.c_str());
                return;
            }
            if (text.size() == 7) value = (value << 8) | 0xFF;
            out = { (Uint8)(value >> 24), (Uint8)(value >> 16), (Uint8)(value >> 8), (Uint8)value };
        }

        void reportUnused() const {
            for (const auto& entry : m_Values) {
                SDL_Log("Config: <%s> has no setting called %s", m_Element.c_str(), entry.first.c_str());
            }
        }

    private:
        std::string m_Element;
        std::map<std::string, std::string> m_Values;
    };

} // namespace

bool Config::load(const std::string& path) {
    *this = Config();

    std::string text = readWholeFile(path);
    if (text.empty()) {
        return false;
    }
    text = stripComments(text);

    size_t pos = 0;
    while ((pos = text.find('<', pos)) != std::string::npos) {
        const size_t end = findTagEnd(text, pos);
        if (end == std::string::npos) {
            SDL_Log("Config: a tag is never closed, the rest of the file was ignored");
            break;
        }
        parseTag(text.substr(pos + 1, end - pos - 1));
        pos = end + 1;
    }
    return true;
}

void Config::parseTag(const std::string& tag) {
    size_t i = 0;
    const size_t n = tag.size();

    while (i < n && isSpace(tag[i])) ++i;
    if (i >= n || tag[i] == '/' || tag[i] == '?' || tag[i] == '!') {
        return;
    }

    // element name
    const size_t nameStart = i;
    while (i < n && !isSpace(tag[i]) && tag[i] != '/') ++i;
    const std::string element = tag.substr(nameStart, i - nameStart);
    if (element == "Data") {
        return;
    }

    // attributes:  Key = "value"
    Attributes attributes(element);
    while (i < n) {
        while (i < n && (isSpace(tag[i]) || tag[i] == '/')) ++i;
        const size_t keyStart = i;
        while (i < n && !isSpace(tag[i]) && tag[i] != '=' && tag[i] != '/') ++i;
        const std::string key = tag.substr(keyStart, i - keyStart);
        while (i < n && isSpace(tag[i])) ++i;
        if (key.empty() || i >= n || tag[i] != '=') {
            continue;
        }
        ++i;
        while (i < n && isSpace(tag[i])) ++i;
        if (i >= n || (tag[i] != '"' && tag[i] != '\'')) {
            continue;
        }
        const char quote = tag[i++];
        const size_t valueStart = i;
        while (i < n && tag[i] != quote) ++i;
        if (!attributes.add(key, decodeEntities(tag.substr(valueStart, i - valueStart)))) {
            SDL_Log("Config: <%s> has %s twice, the whole line was ignored", element.c_str(), key.c_str());
            return;
        }
        if (i < n) ++i;
    }

    if (element == "Tiles") {
        attributes.read("Image", m_Tiles.image);
        attributes.read("Width", m_Tiles.width);
        attributes.read("Height", m_Tiles.height);
    }
    else if (element == "Numbers") {
        NumberConfig numbers;
        attributes.read("Name", numbers.name);
        attributes.read("From", numbers.from);
        attributes.read("To", numbers.to);
        attributes.read("Plus", numbers.showPlus);
        attributes.read("Colour", numbers.colour);
        attributes.read("Background", numbers.background);
        // 3 characters is all that fits on a 16 pixel tile
        if (numbers.from > numbers.to || numbers.from < -99 || numbers.to > 999) {
            SDL_Log("Config: <Numbers> needs From <= To, within -99 to 999, line ignored");
            return;
        }
        m_Numbers.push_back(numbers);
    }
    else if (element == "Arrows") {
        NumberConfig arrows;
        arrows.arrows = 36;
        attributes.read("Name", arrows.name);
        attributes.read("Count", arrows.arrows);
        attributes.read("Blanks", arrows.blanks);
        attributes.read("Start", arrows.start);
        attributes.read("Clockwise", arrows.clockwise);
        attributes.read("Colour", arrows.colour);
        attributes.read("Background", arrows.background);
        if (arrows.arrows < 1 || arrows.arrows > 360 || arrows.blanks < 0 || arrows.blanks > 360) {
            SDL_Log("Config: <Arrows> needs Count 1 to 360 and Blanks 0 to 360, line ignored");
            return;
        }
        m_Numbers.push_back(arrows);
    }
    else if (element == "HitMap") {
        attributes.read("File", m_HitMap.file);
        attributes.read("TileLayer", m_HitMap.tileLayer);
        attributes.read("HitLayer", m_HitMap.hitLayer);
        attributes.read("AnimLayer", m_HitMap.animLayer);
        attributes.read("HitFill", m_HitMap.hitFill);
        attributes.read("AnimFill", m_HitMap.animFill);
    }
    else if (element == "Anim") {
        attributes.read("FrameRate", m_Anim.frameRate);
        attributes.read("ZeroId", m_Anim.zeroId);
    }
    else if (element == "Pan") {
        attributes.read("Key", m_Pan.key);
        attributes.read("Button", m_Pan.button);
    }
    else if (element == "HitView") {
        attributes.read("AlphaMin", m_HitView.alphaMin);
        attributes.read("AlphaMax", m_HitView.alphaMax);
    }
    else if (element == "Font") {
        attributes.read("File", m_Font.file);
        attributes.read("Size", m_Font.size);
        attributes.read("UISize", m_Font.uiSize);
    }
    else if (element == "Map") {
        attributes.read("Width", m_Map.width);
        attributes.read("Height", m_Map.height);
        attributes.read("AddLayers", m_Map.addLayers);
    }
    else if (element == "View") {
        attributes.read("PickerScale", m_View.pickerScale);
        attributes.read("MapScale", m_View.mapScale);
        attributes.read("MapScalePercent", m_View.mapScalePercent);
        attributes.read("WheelScrollTiles", m_View.wheelScrollTiles);
    }
    else if (element == "Layer") {
        int id = 0;
        LayerConfig layer;
        attributes.read("ID", id);
        attributes.read("Name", layer.name);
        //attributes.read("Role", layer.role);
        attributes.read("Enabled", layer.enabled);
        attributes.read("Locked", layer.locked);
        
        attributes.read("LogicalOnly", layer.logical);

        if (id < 1 || id > Map::kMaxLayers || layer.name.empty()) {
            SDL_Log("Config: a <Layer> needs a Name and an ID from 1 to %d, line ignored", Map::kMaxLayers);
            return;
        }
        if (id == 1 && !layer.enabled) {
            SDL_Log("Config: layer 1 can't be disabled");
            layer.enabled = true;
        }
        if (!m_Layers[id - 1].name.empty()) {
            SDL_Log("Config: layer ID %d is used twice, the later line wins", id);
        }
        m_Layers[id - 1] = layer;
    }
    else {
        SDL_Log("Config: unknown element <%s> ignored", element.c_str());
        return;
    }
    attributes.reportUnused();
}

const LayerConfig* Config::layer(int index) const {
    if (index < 0 || index >= (int)m_Layers.size()) {
        return nullptr;
    }
    const LayerConfig& layer = m_Layers[index];
    return (!layer.name.empty() && layer.enabled) ? &layer : nullptr;
}

const LayerConfig* Config::findLayer(const std::string& name) const {
    for (int i = 0; i < (int)m_Layers.size(); ++i) {
        const LayerConfig* config = layer(i);
        if (config && config->name == name) {
            return config;
        }
    }
    return nullptr;
}
