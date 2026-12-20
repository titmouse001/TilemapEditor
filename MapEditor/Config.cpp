#include "Config.h"

#include <SDL3/SDL.h>
#include <cstdlib>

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

} // namespace

bool Config::load(const std::string& path) {
    std::string text = readWholeFile(path);
    if (text.empty()) {
        return false;
    }
    text = stripComments(text);

    size_t pos = 0;
    while ((pos = text.find('<', pos)) != std::string::npos) {
        const size_t end = text.find('>', pos);
        if (end == std::string::npos) {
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
    if (element != "integer" && element != "string") {
        return;
    }

    // attributes:  Name = "x"  Value = "y"
    std::map<std::string, std::string> attributes;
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
        attributes[key] = decodeEntities(tag.substr(valueStart, i - valueStart));
        if (i < n) ++i;
    }

    const auto nameIt = attributes.find("Name");
    const auto valueIt = attributes.find("Value");
    if (nameIt == attributes.end() || valueIt == attributes.end()) {
        return;
    }

    if (element == "integer") {
        m_Ints[nameIt->second] = std::atoi(valueIt->second.c_str());
    }
    else {
        m_Strings[nameIt->second] = valueIt->second;
    }
}

int Config::getInt(const std::string& name, int defaultValue) const {
    const auto it = m_Ints.find(name);
    return it != m_Ints.end() ? it->second : defaultValue;
}

std::string Config::getString(const std::string& name, const std::string& defaultValue) const {
    const auto it = m_Strings.find(name);
    return it != m_Strings.end() ? it->second : defaultValue;
}

bool Config::hasString(const std::string& name) const {
    return m_Strings.find(name) != m_Strings.end();
}

std::string Config::getLayerName(int index) const {
    return getString("Layer" + std::to_string(index + 1));
}
