#pragma once

#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "TextRenderer.h"

// A small modal dialog with a few numeric fields, optional tick boxes and OK / Cancel buttons.
// Used for "New Map" and "Resize Map" (the old editor drew these itself too).
//   Tab moves between the fields and tick boxes, Space ticks, Enter = OK, Esc = Cancel.
class InputDialog {
public:

    enum class Result { None, Ok, Cancel };

    struct Field {
        std::string label;
        std::string text;
    };

    struct Check {
        std::string label;
        bool checked = false;
    };

    void open(SDL_Window* window, const std::string& title, const std::string& okLabel,
              const std::vector<Field>& fields, const std::vector<Check>& checks = {});
    void close();
    bool isOpen() const { return m_Open; }

    // Feed every event in while the dialog is open.
    Result handleEvent(const SDL_Event& event);

    void render(SDL_Renderer* renderer, TextRenderer& text, int windowW, int windowH);

    int getValue(int field) const;
    bool getChecked(int check) const;

    static constexpr int kMaxValue = 65535;

private:

    struct Layout {
        SDL_FRect box, okButton, cancelButton;
        std::vector<SDL_FRect> inputs;
        std::vector<SDL_FRect> checks;      // the whole row of a tick box (box + label)
    };

    Layout computeLayout(int windowW, int windowH) const;
    int focusCount() const { return (int)(m_Fields.size() + m_Checks.size()); }
    bool focusIsField() const { return m_Focus < (int)m_Fields.size(); }

    SDL_Window* m_Window = nullptr;
    bool m_Open = false;
    std::string m_Title, m_OkLabel;
    std::vector<Field> m_Fields;
    std::vector<Check> m_Checks;
    int m_Focus = 0;                // fields first, then tick boxes
    Layout m_Layout;
    int m_WindowW = 800, m_WindowH = 600;
    int m_Hover = -1;               // 0 ok, 1 cancel
};
