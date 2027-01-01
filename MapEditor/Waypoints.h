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
    int baseValue = 0;      // first id that means "WayPoints  "
    int counter = 0;        // id the next placed waypoint will get
    int toMove = 0;         // waypoint currently picked up by the relocate command (0 = none)

    bool enabled() const { return baseValue > 0; }
};

namespace Waypoints {

    // 'W' - drop the next waypoint on a transparent (id 1) cell.
    bool place(MapDataLayer& layer, int x, int y, WaypointState& state);

    // 'E' - pick a waypoint up, press 'E' again somewhere else to put it down.
    bool relocate(MapDataLayer& layer, int x, int y, WaypointState& state);

    // Collects waypoints in sequence order: waypoint number -> cell.
    std::map<int, SDL_Point> collect(const MapDataLayer& layer, int baseValue);

    // Same collection restricted to the cell rectangle [x0, x1) x [y0, y1).
    std::map<int, SDL_Point> collect(const MapDataLayer& layer, int baseValue,
                                     int x0, int y0, int x1, int y1);

    // Highest waypoint id on the layer, or -1 if it has none.
    int highestId(const MapDataLayer& layer, int baseValue);

    // 'T' - fill the track between the waypoint pairs with the distance from the start line,
    // counting up from 2.  Returns the length of the track (0 if nothing was built).
  //  int fillPathCounter(const MapDataLayer& source, MapDataLayer& target, int baseValue);
}
