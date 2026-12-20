#pragma once

#include <map>
#include <string>

#include <SDL3/SDL.h>

#include "MapDataLayer.h"

// Waypoint / path counter tools carried over from the SDL2 editor.
//
// Any tile id >= baseValue (the number of real tiles) is a waypoint.  Waypoint
// number n is stored as the id  baseValue + n.  The waypoint outline of a
// track is drawn as numbered black boxes joined by yellow lines, and the
// 'T' command turns the outline into a "distance from start" counter layer.
struct WaypointState {
    int baseValue = 0;      // first id that means "waypoint"
    int counter = 0;        // id the next placed waypoint will get
    int toMove = 0;         // waypoint currently picked up by the relocate command (0 = none)

    bool enabled() const { return baseValue > 0; }
};

namespace Waypoints {

    // 'W' - drop the next waypoint on a transparent (id 1) cell.
    bool place(MapDataLayer& layer, int x, int y, WaypointState& state);

    // 'E' - pick a waypoint up, press 'E' again somewhere else to put it down.
    bool relocate(MapDataLayer& layer, int x, int y, WaypointState& state);

    // Collects every waypoint on the layer:  waypoint number -> cell.
    std::map<int, SDL_Point> collect(const MapDataLayer& layer, int baseValue);

    // Highest waypoint id on the layer, or -1 if it has none.
    int highestId(const MapDataLayer& layer, int baseValue);

    // 'T' - walk the waypoint outline in 'source' and write the saw tooth "distance"
    // numbers into 'target'.
    void fillPathCounter(const MapDataLayer& source, MapDataLayer& target, int baseValue);
}
