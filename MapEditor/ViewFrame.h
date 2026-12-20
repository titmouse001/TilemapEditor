#pragma once

#include <SDL3/SDL.h>

// A rectangle on screen plus the scale and scroll position of what is shown in it.
class ViewFrame {
public:
    SDL_FRect area;
    float scale = 1.0f;
    bool scrollable = false;
    SDL_Point scrollOffset = { 0, 0 };      // in tiles

    ViewFrame(const SDL_FRect& rect, bool scroll, float scale)
        : area(rect), scale(scale), scrollable(scroll) {
    }

    virtual ~ViewFrame() = default;

    const SDL_FRect& getArea() const { return area; }
    float getScale() const { return scale; }
    void setScale(float s) { scale = s; }

    bool contains(float x, float y) const {
        return x >= area.x && x < area.x + area.w &&
               y >= area.y && y < area.y + area.h;
    }

    SDL_Rect clipRect() const {
        return { (int)area.x, (int)area.y, (int)area.w, (int)area.h };
    }

    void renderBorder(SDL_Renderer* renderer) const {
        SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);     // yellow
        SDL_RenderRect(renderer, &area);
    }
};
