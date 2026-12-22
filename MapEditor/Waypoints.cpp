#include "Waypoints.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {

    struct CellPoint {
        int x;
        int y;
    };

    // The three helpers below are straight ports of the old editor's line walking code.
    // They are deliberately kept as they were so the generated path counter layers
    // come out identical to the ones made by the SDL2 version.

    void mapline(float x1, float y1, float x2, float y2, std::vector<CellPoint>* line) {
        const bool steep = (std::fabs(y2 - y1) > std::fabs(x2 - x1));
        if (steep) {
            std::swap(x1, y1);
            std::swap(x2, y2);
        }
        if (x1 > x2) {
            std::swap(x1, x2);
            std::swap(y1, y2);
        }

        const float dx = (x2 - x1);
        const float dy = std::fabs(y2 - y1);
        float error = dx / 2.0f;
        const int ystep = (y1 < y2) ? 1 : -1;
        int y = (int)y1;
        const int maxX = (int)x2;

        for (int x = (int)x1; x < maxX; x++) {
            if (steep) {
                line->push_back({ y, x });
            }
            else {
                line->push_back({ x, y });
            }
            error -= dy;
            if (error < 0) {
                y += ystep;
                error += dx;
            }
        }
    }

    void maplineDistance(float x1, float y1, float x2, float y2, int* value) {
        const bool steep = (std::fabs(y2 - y1) > std::fabs(x2 - x1));
        if (steep) {
            std::swap(x1, y1);
            std::swap(x2, y2);
        }

        int dir = 1;
        if (x1 > x2) {
            std::swap(x1, x2);
            std::swap(y1, y2);
            dir = -dir;
        }

        const float dx = (x2 - x1);
        const float dy = std::fabs(y2 - y1);
        float error = dx / 2.0f;
        const int ystep = (y1 < y2) ? 1 : -1;
        int y = (int)y1;
        const int maxX = (int)x2;

        if (dir < 0) {
            *value += (int)(maxX - x1);
        }

        for (int x = (int)x1; x < maxX; x++) {
            (*value) += dir;
            error -= dy;
            if (error < 0) {
                y += ystep;
                error += dx;
            }
        }

        if (dir < 0) {
            *value += (int)(maxX - x1);
        }
    }

    void mapline2(float x1, float y1, float x2, float y2, int startVal, int endVal, MapDataLayer& target) {
        const bool steep = (std::fabs(y2 - y1) > std::fabs(x2 - x1));
        if (steep) {
            std::swap(x1, y1);
            std::swap(x2, y2);
        }
        if (x1 > x2) {
            std::swap(x1, x2);
            std::swap(y1, y2);
            std::swap(startVal, endVal);
        }

        const float dx = (x2 - x1);
        const float dy = std::fabs(y2 - y1);
        float error = dx / 2.0f;
        const int ystep = (y1 < y2) ? 1 : -1;
        int y = (int)y1;
        const int maxX = (int)x2;

        const float diff = (float)(endVal - startVal) / (float)(maxX - x1);
        float tot = (float)startVal;

        for (int x = (int)x1; x < maxX; x++) {
            if (steep) {
                target.set(y, x, (int)tot);
            }
            else {
                target.set(x, y, (int)tot);
            }
            tot += diff;
            error -= dy;
            if (error < 0) {
                y += ystep;
                error += dx;
            }
        }
    }

} // namespace

namespace Waypoints {

    bool place(MapDataLayer& layer, int x, int y, WaypointState& state) {
        if (!state.enabled() || layer.locked || !layer.inBounds(x, y)) {
            return false;
        }
        if (layer.get(x, y) != 1) {        // only use if it's the dedicated transparent block
            return false;  // we already have a waypoint in that spot
        }
        layer.set(x, y, state.counter);
        state.counter++;
        return true;
    }

    bool relocate(MapDataLayer& layer, int x, int y, WaypointState& state) {
        if (!state.enabled() || layer.locked || !layer.inBounds(x, y)) {
            return false;
        }

        const int id = layer.get(x, y);
        if (state.toMove >= state.baseValue) {
            // holding a waypoint: put it down on any cell that is not a waypoint
            if (id < state.baseValue) {
                layer.set(x, y, state.toMove);
                state.toMove = 0;
                return true;
            }
        }
        else if (id >= state.baseValue && state.toMove == 0) {
            // pick one up, leaving a transparent block behind
            state.toMove = id;
            layer.set(x, y, 1);
            return true;
        }
        return false;
    }

    std::map<int, SDL_Point> collect(const MapDataLayer& layer, int baseValue) {
        return collect(layer, baseValue, 0, 0, layer.getWidth(), layer.getHeight());
    }

    std::map<int, SDL_Point> collect(const MapDataLayer& layer, int baseValue,
                                     int x0, int y0, int x1, int y1) {
        std::map<int, SDL_Point> found;
        if (baseValue <= 0) {
            return found;
        }

        // Keep the requested rectangle inside the layer.
        x0 = std::clamp(x0, 0, layer.getWidth());
        y0 = std::clamp(y0, 0, layer.getHeight());
        x1 = std::clamp(x1, 0, layer.getWidth());
        y1 = std::clamp(y1, 0, layer.getHeight());

        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                const int id = layer.get(x, y);
                if (id >= baseValue) {
                    found[id - baseValue] = { x, y };
                }
            }
        }
        return found;
    }

    int highestId(const MapDataLayer& layer, int baseValue) {
        int highest = -1;
        if (baseValue <= 0) {
            return highest;
        }
        for (int id : layer.data()) {
            if (id >= baseValue && id > highest) {
                highest = id;
            }
        }
        return highest;
    }

    void fillPathCounter(const MapDataLayer& source, MapDataLayer& target, int baseValue) {
        const std::map<int, SDL_Point> waypoints = collect(source, baseValue);
        if (target.locked || waypoints.size() < 4) {
            return;
        }

        // Waypoints work in groups of four: two on one side of the track and two on the other.
        // A missing waypoint reads as cell (0,0), and a group touching column 0 is skipped (as before).
        auto cellOf = [&](int number) -> CellPoint {
            const auto it = waypoints.find(number);
            return it != waypoints.end() ? CellPoint{ it->second.x, it->second.y } : CellPoint{ 0, 0 };
        };

        const int lastNumber = waypoints.rbegin()->first;
        int val = 2;

        for (int i = 0; i + 3 <= lastNumber; i += 2) {
            CellPoint p[4];
            bool skip = false;
            for (int k = 0; k < 4; ++k) {
                p[k] = cellOf(i + k);
                if (p[k].x == 0) {
                    skip = true;
                }
            }
            if (skip) {
                continue;
            }

            std::vector<CellPoint> startPointsInLine;
            std::vector<CellPoint> endPointsInLine;
            mapline((float)p[0].x, (float)p[0].y, (float)p[1].x, (float)p[1].y, &startPointsInLine);
            mapline((float)p[2].x, (float)p[2].y, (float)p[3].x, (float)p[3].y, &endPointsInLine);

            int largest = -1;
            const int keep = val;
            for (const CellPoint& a : startPointsInLine) {
                for (const CellPoint& b : endPointsInLine) {
                    val = keep;
                    maplineDistance((float)a.x, (float)a.y, (float)b.x, (float)b.y, &val);
                    if (val > largest) {
                        largest = val;
                    }
                }
            }

            const int startVal = keep;
            const int endVal = largest;
            for (const CellPoint& a : startPointsInLine) {
                for (const CellPoint& b : endPointsInLine) {
                    mapline2((float)a.x, (float)a.y, (float)b.x, (float)b.y, startVal, endVal, target);
                }
            }
            val = largest;
        }
    }
}
