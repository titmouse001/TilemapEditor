#pragma once

#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "HelpText.h"
#include "TextRenderer.h"

// The Help window: a second, resizable window with scrolling text.  It is a child of the
// editor window, so it stays on top of the editor, and it takes the focus when it opens.
// Close it with Esc, F1 or the window's close button.
class HelpWindow {
public:

    ~HelpWindow() { close(); }

    // Opens the window (or brings it to the front if it is already open).
    bool open(SDL_Window* parent, const std::string& fontPath, float fontSize);
    void close();
    bool isOpen() const { return m_Window != nullptr; }
    SDL_WindowID getWindowID() const { return m_Window ? SDL_GetWindowID(m_Window) : 0; }

    // Which window an SDL event is for (0 if it has no window).
    static SDL_WindowID eventWindowID(const SDL_Event& e);

    // Handles an event that belongs to this window.
    void handleEvent(const SDL_Event& e);

    void render();

    // for tests and tools
    SDL_Window* getWindow() { return m_Window; }
    SDL_Renderer* getRenderer() { return m_Renderer; }
    int getScroll() const { return m_Scroll; }
    int getMaxScroll();
    int getLineCount() const { return (int)m_Lines.size(); }

private:

    struct Line {
        std::string text;
        HelpStyle style;
        int x;              // left edge of the text
        int y;              // top, in content pixels
    };

    void layoutText(int width);
    void scrollBy(int pixels);
    void setScroll(int pixels);
    int viewHeight() const;
    SDL_FRect thumbRect();

    SDL_Window* m_Window = nullptr;
    SDL_Renderer* m_Renderer = nullptr;
    TextRenderer m_Body;
    TextRenderer m_Heading;

    std::vector<Line> m_Lines;
    int m_LayoutWidth = -1;
    int m_ContentHeight = 0;
    int m_Scroll = 0;
    int m_WinW = 0, m_WinH = 0;

    bool m_DraggingThumb = false;
    float m_GrabOffset = 0;
};
