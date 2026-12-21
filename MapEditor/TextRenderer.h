#pragma once

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <string>
#include <unordered_map>

// Small wrapper around SDL3_ttf's renderer text engine.  TTF_Text objects are
// cached by string so labels that are drawn every frame (waypoint numbers,
// the status bar ...) do not get rebuilt every frame.
class TextRenderer {
public:

    ~TextRenderer() { shutdown(); }

    bool init(SDL_Renderer* renderer, const std::string& fontPath, float pointSize) {
        shutdown();
        m_Font = TTF_OpenFont(fontPath.c_str(), pointSize);
        if (!m_Font) {
            SDL_Log("Failed to load font '%s': %s", fontPath.c_str(), SDL_GetError());
            return false;
        }
        m_Engine = TTF_CreateRendererTextEngine(renderer);
        if (!m_Engine) {
            SDL_Log("Failed to create text engine: %s", SDL_GetError());
            shutdown();
            return false;
        }
        return true;
    }

    void shutdown() {
        for (auto& entry : m_Cache) {
            TTF_DestroyText(entry.second);
        }
        m_Cache.clear();
        if (m_Engine) {
            TTF_DestroyRendererTextEngine(m_Engine);
            m_Engine = nullptr;
        }
        if (m_Font) {
            TTF_CloseFont(m_Font);
            m_Font = nullptr;
        }
    }

    bool isReady() const { return m_Font && m_Engine; }

    void draw(const std::string& s, float x, float y, SDL_Color color = { 255, 255, 255, 255 }) {
        TTF_Text* text = getText(s);
        if (!text) return;
        TTF_SetTextColor(text, color.r, color.g, color.b, color.a);
        TTF_DrawRendererText(text, x, y);
    }

    void drawCentered(const std::string& s, const SDL_FRect& rect, SDL_Color color = { 255, 255, 255, 255 }) {
        int w = 0, h = 0;
        measure(s, &w, &h);
        draw(s, rect.x + (rect.w - w) * 0.5f, rect.y + (rect.h - h) * 0.5f, color);
    }

    void measure(const std::string& s, int* w, int* h) {
        TTF_Text* text = getText(s);
        int tw = 0, th = 0;
        if (text) {
            TTF_GetTextSize(text, &tw, &th);
        }
        if (w) *w = tw;
        if (h) *h = th;
    }

    int lineHeight() const { return m_Font ? TTF_GetFontHeight(m_Font) : 0; }

    // Width of a string without putting it in the cache (used while wrapping long texts).
    int measureString(const std::string& s) const {
        int w = 0, h = 0;
        if (m_Font) TTF_GetStringSize(m_Font, s.c_str(), 0, &w, &h);
        return w;
    }

private:

    TTF_Text* getText(const std::string& s) {
        if (!isReady()) return nullptr;
        auto it = m_Cache.find(s);
        if (it != m_Cache.end()) {
            return it->second;
        }
        if (m_Cache.size() > 1024) {   // keep the cache bounded (e.g. while typing)
            for (auto& entry : m_Cache) {
                TTF_DestroyText(entry.second);
            }
            m_Cache.clear();
        }
        TTF_Text* text = TTF_CreateText(m_Engine, m_Font, s.c_str(), 0);
        if (text) {
            m_Cache[s] = text;
        }
        return text;
    }

    TTF_Font* m_Font = nullptr;
    TTF_TextEngine* m_Engine = nullptr;
    std::unordered_map<std::string, TTF_Text*> m_Cache;
};
