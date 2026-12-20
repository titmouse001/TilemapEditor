#include "InputDialog.h"

#include <algorithm>
#include <cstdlib>

namespace {
    bool inside(const SDL_FRect& r, float x, float y) {
        return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
    }
}

void InputDialog::open(SDL_Window* window, const std::string& title, const std::string& okLabel,
                       const std::vector<Field>& fields) {
    m_Window = window;
    m_Title = title;
    m_OkLabel = okLabel;
    m_Fields = fields;
    m_Focus = 0;
    m_Open = true;
    SDL_StartTextInput(m_Window);
}

void InputDialog::close() {
    if (m_Open && m_Window) {
        SDL_StopTextInput(m_Window);
    }
    m_Open = false;
}

int InputDialog::getValue(int field) const {
    if (field < 0 || field >= (int)m_Fields.size()) return 0;
    const long v = std::atol(m_Fields[field].text.c_str());
    return (int)std::min<long>(std::max<long>(v, 0), kMaxValue);
}

InputDialog::Layout InputDialog::computeLayout(int windowW, int windowH) const {
    Layout l;
    const float w = 320.0f;
    const float h = 62.0f + 28.0f * (float)m_Fields.size() + 40.0f;
    l.box = { (windowW - w) * 0.5f, (windowH - h) * 0.5f, w, h };
    for (size_t i = 0; i < m_Fields.size(); ++i) {
        l.inputs.push_back({ l.box.x + 110.0f, l.box.y + 44.0f + 28.0f * (float)i, 80.0f, 22.0f });
    }
    l.okButton = { l.box.x + w - 200.0f, l.box.y + h - 34.0f, 100.0f, 24.0f };
    l.cancelButton = { l.box.x + w - 90.0f, l.box.y + h - 34.0f, 80.0f, 24.0f };
    return l;
}

InputDialog::Result InputDialog::handleEvent(const SDL_Event& e) {
    if (!m_Open) return Result::None;
    m_Layout = computeLayout(m_WindowW, m_WindowH);

    switch (e.type) {
    case SDL_EVENT_TEXT_INPUT: {
        std::string& s = m_Fields[m_Focus].text;
        for (const char* c = e.text.text; *c; ++c) {
            if (*c >= '0' && *c <= '9' && s.size() < 5) s.push_back(*c);
        }
        if (getValue(m_Focus) == kMaxValue) s = std::to_string(kMaxValue);
        break;
    }
    case SDL_EVENT_KEY_DOWN:
        switch (e.key.key) {
        case SDLK_BACKSPACE:
            if (!m_Fields[m_Focus].text.empty()) m_Fields[m_Focus].text.pop_back();
            break;
        case SDLK_TAB:
            m_Focus = (m_Focus + 1) % (int)m_Fields.size();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            return Result::Ok;
        case SDLK_ESCAPE:
            return Result::Cancel;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        m_Hover = inside(m_Layout.okButton, e.motion.x, e.motion.y) ? 0
                : inside(m_Layout.cancelButton, e.motion.x, e.motion.y) ? 1 : -1;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button != SDL_BUTTON_LEFT) break;
        if (inside(m_Layout.okButton, e.button.x, e.button.y)) return Result::Ok;
        if (inside(m_Layout.cancelButton, e.button.x, e.button.y)) return Result::Cancel;
        for (size_t i = 0; i < m_Layout.inputs.size(); ++i) {
            if (inside(m_Layout.inputs[i], e.button.x, e.button.y)) m_Focus = (int)i;
        }
        break;
    }
    return Result::None;
}

void InputDialog::render(SDL_Renderer* renderer, TextRenderer& text, int windowW, int windowH) {
    if (!m_Open) return;
    m_WindowW = windowW;
    m_WindowH = windowH;
    m_Layout = computeLayout(windowW, windowH);
    const SDL_Color black = { 0, 0, 0, 255 };

    // grey out everything behind the dialog
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 128);
    const SDL_FRect screen = { 0, 0, (float)windowW, (float)windowH };
    SDL_RenderFillRect(renderer, &screen);

    SDL_SetRenderDrawColor(renderer, 200, 200, 255, 255);
    SDL_RenderFillRect(renderer, &m_Layout.box);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderRect(renderer, &m_Layout.box);

    text.draw(m_Title, m_Layout.box.x + 8, m_Layout.box.y + 8, black);

    for (size_t i = 0; i < m_Fields.size(); ++i) {
        const SDL_FRect& in = m_Layout.inputs[i];
        text.draw(m_Fields[i].label, m_Layout.box.x + 8, in.y + 2, black);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderFillRect(renderer, &in);
        SDL_SetRenderDrawColor(renderer, (int)i == m_Focus ? 0 : 90, (int)i == m_Focus ? 0 : 90, (int)i == m_Focus ? 200 : 90, 255);
        SDL_RenderRect(renderer, &in);
        std::string shown = m_Fields[i].text;
        if ((int)i == m_Focus && ((SDL_GetTicks() / 500) & 1) == 0) shown += "|";
        text.draw(shown, in.x + 4, in.y + 2, black);
    }

    const SDL_FRect* buttons[2] = { &m_Layout.okButton, &m_Layout.cancelButton };
    const std::string labels[2] = { m_OkLabel, "Cancel" };
    for (int b = 0; b < 2; ++b) {
        SDL_SetRenderDrawColor(renderer, m_Hover == b ? 230 : 188, m_Hover == b ? 230 : 188, m_Hover == b ? 230 : 188, 255);
        SDL_RenderFillRect(renderer, buttons[b]);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderRect(renderer, buttons[b]);
        text.drawCentered(labels[b], *buttons[b], black);
    }
}
