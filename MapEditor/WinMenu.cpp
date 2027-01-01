#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "WinMenu.h"
#include "Commands.h"

namespace {

    HWND    g_Hwnd = nullptr;
    WNDPROC g_OldProc = nullptr;
    HMENU   g_LayerMenu = nullptr;
    HMENU   g_EditMenu = nullptr;
    HMENU   g_AnimMenu = nullptr;
    Uint32  g_CommandEvent = 0;
    Uint32  g_MenuEvent = 0;
    const int kLayerFixedItems = 8;     // Add, Remove, Hide, Show, Lock, Unlock, Clear Layer, separator

    void pushEvent(Uint32 type, Sint32 code) {
        SDL_Event e;
        SDL_zero(e);
        e.type = type;
        e.user.code = code;
        SDL_PushEvent(&e);
    }

    // We sit in front of SDL's window procedure so we see messages that are SENT to the window
    // (SDL's message hook only sees posted ones).  That lets us know when a menu is open, so
    // clicks that belong to the menu never reach the map as paint clicks.
    LRESULT CALLBACK MenuSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
        case WM_COMMAND:
            if (HIWORD(wParam) == 0 && lParam == 0) {       // from a menu
                pushEvent(g_CommandEvent, (Sint32)LOWORD(wParam));
                return 0;
            }
            break;
        case WM_ENTERMENULOOP:
            pushEvent(g_MenuEvent, 1);
            break;
        case WM_EXITMENULOOP:
            pushEvent(g_MenuEvent, 0);
            break;
        }
        return CallWindowProcW(g_OldProc, hwnd, msg, wParam, lParam);
    }

    std::wstring widen(const std::string& s) {
        if (s.empty()) return std::wstring();
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
        std::wstring w(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
        return w;
    }

    void add(HMENU menu, UINT_PTR id, const wchar_t* text) {
        AppendMenuW(menu, MF_STRING, id, text);
    }
}

namespace WinMenu {

    void create(SDL_Window* window, Uint32 commandEventType, Uint32 menuEventType) {
        g_CommandEvent = commandEventType;
        g_MenuEvent = menuEventType;
        g_Hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
        if (!g_Hwnd) return;

        HMENU bar = CreateMenu();

        HMENU file = CreatePopupMenu();
        add(file, CMD_FILE_NEW, L"New...\tCtrl+N");
        add(file, CMD_FILE_NEW_HITMAP, L"New Hit Map\tCtrl+H");
        add(file, CMD_FILE_OPEN, L"Open...\tCtrl+O");
        add(file, CMD_FILE_SAVE, L"Save...\tCtrl+S");
        AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
        add(file, CMD_FILE_EXIT, L"Exit");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)file, L"File");

        // The radio group (Fill .. Waypoints) must stay contiguous, see setDrawMode().
        g_EditMenu = CreatePopupMenu();
        add(g_EditMenu, CMD_EDIT_UNDO, L"Undo\tCtrl+Z / U");
        AppendMenuW(g_EditMenu, MF_SEPARATOR, 0, nullptr);
        add(g_EditMenu, CMD_EDIT_FILL, L"Fill");
        add(g_EditMenu, CMD_EDIT_FILL_RANDOM, L"Fill Random");
        add(g_EditMenu, CMD_EDIT_DRAW, L"Draw");
        add(g_EditMenu, CMD_EDIT_DRAW_RANDOM, L"Draw Random");
        add(g_EditMenu, CMD_EDIT_LINE_JOINED, L"Line (Joined)\tL");
        add(g_EditMenu, CMD_EDIT_LINE_SOLID, L"Line (Overlap)");
        AppendMenuW(g_EditMenu, MF_SEPARATOR, 0, nullptr);
        add(g_EditMenu, CMD_EDIT_PATTERN, L"Brush As Pattern\tM");
        AppendMenuW(g_EditMenu, MF_SEPARATOR, 0, nullptr);
        add(g_EditMenu, CMD_EDIT_WAYPOINTS, L"Waypoints\tQ");
     //   add(g_EditMenu, CMD_EDIT_PATH_COUNTER, L"Build Path Counter\tT");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)g_EditMenu, L"Edit");

        HMENU brush = CreatePopupMenu();
        add(brush, CMD_BRUSH_PICK, L"Pick Brush\tP");
        add(brush, CMD_BRUSH_SHUFFLE_LEFT, L"Shuffle LB");
        add(brush, CMD_BRUSH_SHUFFLE_RIGHT, L"Shuffle RB");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)brush, L"Brush");

        g_LayerMenu = CreatePopupMenu();
        add(g_LayerMenu, CMD_LAYER_ADD, L"Add");
        add(g_LayerMenu, CMD_LAYER_REMOVE, L"Remove");
        add(g_LayerMenu, CMD_LAYER_HIDE, L"Hide\tSpace");
        add(g_LayerMenu, CMD_LAYER_SHOW, L"Show\tSpace");
        add(g_LayerMenu, CMD_LAYER_LOCK, L"Lock\tK");
        add(g_LayerMenu, CMD_LAYER_UNLOCK, L"Unlock\tK");
        add(g_LayerMenu, CMD_LAYER_CLEAR, L"Clear Layer");
        AppendMenuW(g_LayerMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)g_LayerMenu, L"Layer");

        HMENU map = CreatePopupMenu();
        add(map, CMD_MAP_CLEAR, L"Clear All Layers");
        add(map, CMD_LAYER_CLEAR, L"Clear Current Layer");
        add(map, CMD_MAP_RESIZE, L"ReSize...");
        add(map, CMD_MAP_FILL_EDGE, L"Fill Edge");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)map, L"Map");

        HMENU view = CreatePopupMenu();
        add(view, CMD_VIEW_ZOOM_IN, L"Zoom In\t+  (Ctrl+Wheel)");
        add(view, CMD_VIEW_ZOOM_OUT, L"Zoom Out\t-");
        add(view, CMD_VIEW_ZOOM_RESET, L"Reset Zoom\tCtrl+0");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)view, L"View");

        g_AnimMenu = CreatePopupMenu();
        add(g_AnimMenu, CMD_ANIM_LOAD, L"Load Hit Map...\tF8");
        add(g_AnimMenu, CMD_ANIM_PLAY, L"Play / Stop\tF5");
        AppendMenuW(g_AnimMenu, MF_SEPARATOR, 0, nullptr);
        add(g_AnimMenu, CMD_ANIM_SLOWER, L"Slower\tF6");
        add(g_AnimMenu, CMD_ANIM_FASTER, L"Faster\tF7");
        for (int i = 0; i < kAnimRateCount; ++i) {
            add(g_AnimMenu, CMD_ANIM_RATE_BASE + i, (std::to_wstring(kAnimRates[i]) + L" fps").c_str());
        }
        AppendMenuW(g_AnimMenu, MF_SEPARATOR, 0, nullptr);
        add(g_AnimMenu, CMD_HITS_OFF, L"Hits: Off\tF9 cycles");
        add(g_AnimMenu, CMD_HITS_COLOURS, L"Hits: Colours");
        add(g_AnimMenu, CMD_HITS_SHADED, L"Hits: Shaded by Number");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)g_AnimMenu, L"Anim");

        HMENU help = CreatePopupMenu();
        add(help, CMD_HELP_HELP, L"Help\tF1");
        add(help, CMD_HELP_ABOUT, L"About MapEdit");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)help, L"Help");

        SetMenu(g_Hwnd, bar);
        g_OldProc = (WNDPROC)SetWindowLongPtrW(g_Hwnd, GWLP_WNDPROC, (LONG_PTR)MenuSubclassProc);
    }

    void setAnim(bool playing, int fps) {
        if (!g_AnimMenu) return;
        CheckMenuItem(g_AnimMenu, CMD_ANIM_PLAY, MF_BYCOMMAND | (playing ? MF_CHECKED : MF_UNCHECKED));
        for (int i = 0; i < kAnimRateCount; ++i) {
            CheckMenuItem(g_AnimMenu, CMD_ANIM_RATE_BASE + i,
                          MF_BYCOMMAND | (fps == kAnimRates[i] ? MF_CHECKED : MF_UNCHECKED));
        }
    }

    void setHits(bool loaded, int mode) {
        if (!g_AnimMenu) return;
        for (int i = 0; i <= CMD_HITS_SHADED - CMD_HITS_OFF; ++i) {
            EnableMenuItem(g_AnimMenu, CMD_HITS_OFF + i, MF_BYCOMMAND | (loaded ? MF_ENABLED : MF_GRAYED));
        }
        CheckMenuRadioItem(g_AnimMenu, CMD_HITS_OFF, CMD_HITS_SHADED, CMD_HITS_OFF + mode, MF_BYCOMMAND);
    }

    void setLayers(const std::vector<std::string>& names, int current) {
        if (!g_LayerMenu) return;
        while (GetMenuItemCount(g_LayerMenu) > kLayerFixedItems) {
            DeleteMenu(g_LayerMenu, kLayerFixedItems, MF_BYPOSITION);
        }
        for (size_t i = 0; i < names.size(); ++i) {
            const std::wstring label = widen(names[i]);
            AppendMenuW(g_LayerMenu, MF_STRING, CMD_LAYER_SELECT_BASE + i, label.c_str());
        }
        if (!names.empty()) {
            CheckMenuRadioItem(g_LayerMenu, kLayerFixedItems, kLayerFixedItems + (UINT)names.size() - 1,
                               kLayerFixedItems + current, MF_BYPOSITION);
        }
    }

    void setDrawMode(int command) {
        if (!g_EditMenu) return;
        CheckMenuRadioItem(g_EditMenu, CMD_EDIT_FILL, CMD_EDIT_WAYPOINTS, command, MF_BYCOMMAND);
    }

    void setPatternChecked(bool checked) {
        if (!g_EditMenu) return;
        CheckMenuItem(g_EditMenu, CMD_EDIT_PATTERN, MF_BYCOMMAND | (checked ? MF_CHECKED : MF_UNCHECKED));
    }
}

#endif // _WIN32
