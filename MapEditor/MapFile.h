#pragma once

#include <string>
#include "Map.h"

// Reads and writes the original ".map" binary format of the SDL2 editor
// (little endian):
//
//   int32  layer count
//   per layer:
//     uint8   name length, then the name (no terminator)
//     int32   width, height, scroll x, scroll y, tile width, tile height
//     uint16  width * height tile ids
namespace MapFile {

    bool save(const std::string& path, const Map& map, int scrollX, int scrollY, std::string* error);

    // Builds the layers of 'map' (which must be empty).  On failure 'map' is left untouched.
    bool load(const std::string& path, Map& map, TileSet* tileset, int* scrollX, int* scrollY, std::string* error);
}
