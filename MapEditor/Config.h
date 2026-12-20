#pragma once

#include <map>
#include <string>

// Reads the old Configuration.xml format:
//
//   <Data>
//     <integer Name="MapWidth" Value="128" />
//     <string  Name="Layer1"   Value="First Layer" />
//   </Data>
//
// This replaces the tinyxml dependency the SDL2 version needed.  It only
// understands this simple flat format, which is all the editor ever used.
class Config {
public:

    bool load(const std::string& path);

    int         getInt(const std::string& name, int defaultValue) const;
    std::string getString(const std::string& name, const std::string& defaultValue = "") const;
    bool        hasString(const std::string& name) const;

    // 0 based layer index -> "Layer1".."Layer9" entry (empty if not configured)
    std::string getLayerName(int index) const;

private:
    void parseTag(const std::string& tag);

    std::map<std::string, int>          m_Ints;
    std::map<std::string, std::string>  m_Strings;
};
