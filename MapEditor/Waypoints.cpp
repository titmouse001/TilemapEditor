#include "Waypoints.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace {

    constexpr int   kFirstValue = 2;        // 0 and 1 are the empty / transparent tiles
    constexpr float kEdgeReach  = 0.5f;     // cells this close to an outline count as on the track

    struct Vec {
        float x;
        float y;
    };

    // A pair of waypoints: a line across the track.  Every point on it is the same distance round.
    struct Gate {
        Vec a;
        Vec b;
    };

    float length(Vec p, Vec q) {
        return std::hypot(q.x - p.x, q.y - p.y);
    }

    Vec middle(const Gate& g) {
        return { (g.a.x + g.b.x) * 0.5f, (g.a.y + g.b.y) * 0.5f };
    }

    // Distance from p to the nearest point of the segment u-v.
    float distanceToSegment(Vec p, Vec u, Vec v) {
        const float dx = v.x - u.x;
        const float dy = v.y - u.y;
        const float lengthSq = dx * dx + dy * dy;
        float t = 0.0f;
        if (lengthSq > 0.0f) {
            t = std::clamp(((p.x - u.x) * dx + (p.y - u.y) * dy) / lengthSq, 0.0f, 1.0f);
        }
        return length(p, { u.x + dx * t, u.y + dy * t });
    }

    bool insidePolygon(Vec p, const Vec (&corner)[4]) {
        bool inside = false;
        for (int i = 0, j = 3; i < 4; j = i++) {
            const Vec u = corner[i];
            const Vec v = corner[j];
            if ((u.y > p.y) != (v.y > p.y) &&
                p.x < u.x + (v.x - u.x) * (p.y - u.y) / (v.y - u.y)) {
                inside = !inside;
            }
        }
        return inside;
    }

    // Swap the ends of 'next' if that stops the two sides of the track crossing over,
    // so it doesn't matter which side of a pair was placed first.
    void matchSides(const Gate& previous, Gate& next) {
        if (length(previous.a, next.b) + length(previous.b, next.a) <
            length(previous.a, next.a) + length(previous.b, next.b)) {
            std::swap(next.a, next.b);
        }
    }

    struct Section {
        Gate from;
        Gate to;
        float start;    // distance round the track at 'from'
        float size;     // distance covered, measured down the middle of the track
    };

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

    //int fillPathCounter(const MapDataLayer& source, MapDataLayer& target, int baseValue) {
    //    const std::map<int, SDL_Point> waypoints = collect(source, baseValue);
    //    if (target.locked || waypoints.size() < 4) {
    //        return 0;
    //    }

    //    // Waypoints 0+1 make the first gate (the start line), 2+3 the next, and so on.
    //    const int gateCount = (waypoints.rbegin()->first + 1) / 2;
    //    std::vector<Gate> gates(gateCount);
    //    std::vector<bool> present(gateCount, false);
    //    for (int i = 0; i < gateCount; ++i) {
    //        const auto a = waypoints.find(i * 2);
    //        const auto b = waypoints.find(i * 2 + 1);
    //        if (a == waypoints.end() || b == waypoints.end()) {
    //            continue;   // a missing waypoint leaves a gap in the track
    //        }
    //        gates[i] = { { (float)a->second.x, (float)a->second.y },
    //                     { (float)b->second.x, (float)b->second.y } };
    //        present[i] = true;
    //    }

    //    std::vector<Section> sections;
    //    float total = 0.0f;
    //    auto addSection = [&](const Gate& from, Gate to) {
    //        matchSides(from, to);
    //        const float size = length(middle(from), middle(to));
    //        sections.push_back({ from, to, total, size });
    //        total += size;
    //    };
    //    for (int i = 0; i + 1 < gateCount; ++i) {
    //        if (present[i] && present[i + 1]) {
    //            addSection(gates[i], gates[i + 1]);
    //        }
    //    }
    //    if (sections.empty() || total < 1.0f) {
    //        return 0;
    //    }

    //    // It's a lap if the last gate ends up near the first: within two track widths.
    //    bool closed = false;
    //    if (gateCount >= 3 && present.front() && present.back()) {
    //        const Gate& first = gates.front();
    //        const Gate& last = gates.back();
    //        const float width = std::max(length(first.a, first.b), length(last.a, last.b));
    //        if (length(middle(last), middle(first)) <= width * 2.0f) {
    //            addSection(last, first);
    //            closed = true;
    //        }
    //    }

    //    // A whole number of counts per lap, so  laps * lapLength + cell  has no jump.
    //    const int lapLength = (int)std::lround(total);
    //    const float scale = (float)lapLength / total;

    //    const int w = target.getWidth();
    //    const int h = target.getHeight();
    //    std::vector<int> values((size_t)w * h, target.m_ClearValue);
    //    std::vector<float> misses((size_t)w * h, std::numeric_limits<float>::max());

    //    for (const Section& s : sections) {
    //        const Vec corner[4] = { s.from.a, s.from.b, s.to.b, s.to.a };
    //        float minX = corner[0].x, maxX = corner[0].x;
    //        float minY = corner[0].y, maxY = corner[0].y;
    //        for (const Vec& c : corner) {
    //            minX = std::min(minX, c.x);
    //            maxX = std::max(maxX, c.x);
    //            minY = std::min(minY, c.y);
    //            maxY = std::max(maxY, c.y);
    //        }

    //        for (int y = std::max(0, (int)minY - 1); y <= std::min(h - 1, (int)maxY + 1); ++y) {
    //            for (int x = std::max(0, (int)minX - 1); x <= std::min(w - 1, (int)maxX + 1); ++x) {
    //                const Vec p = { (float)x, (float)y };

    //                // How far outside this section the cell is (0 = inside it).
    //                float miss = 0.0f;
    //                if (!insidePolygon(p, corner)) {
    //                    miss = std::numeric_limits<float>::max();
    //                    for (int i = 0, j = 3; i < 4; j = i++) {
    //                        miss = std::min(miss, distanceToSegment(p, corner[i], corner[j]));
    //                    }
    //                    if (miss > kEdgeReach + 0.001f) {
    //                        continue;
    //                    }
    //                }

    //                // The section that holds the cell best wins; on a tie the earlier one does,
    //                // which keeps the start line itself at the low number.
    //                const size_t index = x + (size_t)y * w;
    //                if (miss >= misses[index]) {
    //                    continue;
    //                }
    //                misses[index] = miss;

    //                // 0 on the 'from' gate, 1 on the 'to' gate.  Round a corner the gates are at an
    //                // angle, so equal values fan out: quick steps inside, repeats outside.
    //                const float d0 = distanceToSegment(p, s.from.a, s.from.b);
    //                const float d1 = distanceToSegment(p, s.to.a, s.to.b);
    //                const float t = (d0 + d1) > 0.0f ? d0 / (d0 + d1) : 0.5f;

    //                int distance = (int)std::lround((s.start + t * s.size) * scale);
    //                if (closed) {
    //                    distance %= lapLength;
    //                }
    //                values[index] = kFirstValue + distance;
    //            }
    //        }
    //    }

    //    // Written in one pass, which also clears anything left from an earlier outline.
    //    for (int y = 0; y < h; ++y) {
    //        for (int x = 0; x < w; ++x) {
    //            target.set(x, y, values[x + (size_t)y * w]);
    //        }
    //    }
    //    return lapLength;
    //}
}
