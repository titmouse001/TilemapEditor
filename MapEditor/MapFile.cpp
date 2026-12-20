#include "MapFile.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <memory>

namespace {

    struct IOCloser {
        void operator()(SDL_IOStream* io) const { if (io) SDL_CloseIO(io); }
    };
    typedef std::unique_ptr<SDL_IOStream, IOCloser> IOPtr;

    bool fail(std::string* error, const std::string& message) {
        if (error) *error = message;
        return false;
    }

    bool readI32(SDL_IOStream* io, int* value) {
        Uint32 v;
        if (!SDL_ReadU32LE(io, &v)) return false;
        *value = (int)v;
        return true;
    }

    constexpr int kMaxLayersOnLoad = 64;
    constexpr long long kMaxCellsPerLayer = 16LL * 1024 * 1024;
}

namespace MapFile {

    bool save(const std::string& path, const Map& map, int scrollX, int scrollY, std::string* error) {
        IOPtr io(SDL_IOFromFile(path.c_str(), "wb"));
        if (!io) {
            return fail(error, std::string("Could not create file: ") + SDL_GetError());
        }

        bool ok = SDL_WriteU32LE(io.get(), (Uint32)map.layerCount());
        for (const auto& layer : map.layers) {
            const std::string& name = layer->name;
            const Uint8 length = (Uint8)std::min<size_t>(name.size(), 255);
            ok = ok && SDL_WriteU8(io.get(), length);
            ok = ok && (length == 0 || SDL_WriteIO(io.get(), name.data(), length) == length);
            ok = ok && SDL_WriteU32LE(io.get(), (Uint32)layer->getWidth());
            ok = ok && SDL_WriteU32LE(io.get(), (Uint32)layer->getHeight());
            ok = ok && SDL_WriteU32LE(io.get(), (Uint32)scrollX);
            ok = ok && SDL_WriteU32LE(io.get(), (Uint32)scrollY);
            ok = ok && SDL_WriteU32LE(io.get(), (Uint32)layer->m_TileSet->m_TilePixelWidth);
            ok = ok && SDL_WriteU32LE(io.get(), (Uint32)layer->m_TileSet->m_TilePixelHeight);
            for (int id : layer->data()) {
                ok = ok && SDL_WriteU16LE(io.get(), (Uint16)(id < 0 ? 0 : (id > 65535 ? 65535 : id)));
            }
            if (!ok) break;
        }

        if (!ok) {
            return fail(error, std::string("Error while writing file: ") + SDL_GetError());
        }
        return true;
    }

    bool load(const std::string& path, Map& map, TileSet* tileset, int* scrollX, int* scrollY, std::string* error) {
        IOPtr io(SDL_IOFromFile(path.c_str(), "rb"));
        if (!io) {
            return fail(error, std::string("Could not open file: ") + SDL_GetError());
        }

        int layerCount = 0;
        if (!readI32(io.get(), &layerCount) || layerCount < 1 || layerCount > kMaxLayersOnLoad) {
            return fail(error, "This is not a valid map file (bad layer count).");
        }

        Map loaded;
        loaded.setListener(nullptr);
        int firstScrollX = 0, firstScrollY = 0;

        for (int i = 0; i < layerCount; ++i) {
            Uint8 nameLength = 0;
            if (!SDL_ReadU8(io.get(), &nameLength)) {
                return fail(error, "The map file ended unexpectedly.");
            }
            std::string name(nameLength, '\0');
            if (nameLength > 0 && SDL_ReadIO(io.get(), &name[0], nameLength) != nameLength) {
                return fail(error, "The map file ended unexpectedly.");
            }

            int w, h, sx, sy, tw, th;
            if (!readI32(io.get(), &w) || !readI32(io.get(), &h) ||
                !readI32(io.get(), &sx) || !readI32(io.get(), &sy) ||
                !readI32(io.get(), &tw) || !readI32(io.get(), &th)) {
                return fail(error, "The map file ended unexpectedly.");
            }
            if (w < 1 || h < 1 || (long long)w * h > kMaxCellsPerLayer) {
                return fail(error, "The map file has an invalid map size.");
            }

            MapDataLayer* layer = loaded.addLayer(name, tileset, w, h);
            const long long cells = (long long)w * h;
            for (long long c = 0; c < cells; ++c) {
                Uint16 id;
                if (!SDL_ReadU16LE(io.get(), &id)) {
                    return fail(error, "The map file ended unexpectedly.");
                }
                layer->setByIndexNoUndo((int)c, id);
            }
            if (i == 0) {
                firstScrollX = sx;
                firstScrollY = sy;
            }
        }

        if (scrollX) *scrollX = firstScrollX;
        if (scrollY) *scrollY = firstScrollY;
        map = std::move(loaded);
        return true;
    }
}
