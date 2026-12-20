#ifdef _WIN32

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "WinMenu.h"
#include "Commands.h"

namespace {

    HWND  g_Hwnd = nullptr;
    HMENU g_LayerMenu = nullptr;
    HMENU g_EditMenu = nullptr;
    Uint32 g_CommandEvent = 0;
    const int kLayerFixedItems = 6;     // Add, Remove, Hide, Show, Clear, separator

    bool WindowsMessageHook(void* /*userdata*/, MSG* msg) {
        if (msg->message == WM_COMMAND && HIWORD(msg->wParam) == 0 && msg->lParam == 0) {
            SDL_Event e;
            SDL_zero(e);
            e.type = g_CommandEvent;
            e.user.code = (Sint32)LOWORD(msg->wParam);
            SDL_PushEvent(&e);
        }
        return true;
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

    void create(SDL_Window* window, Uint32 commandEventType) {
        g_CommandEvent = commandEventType;
        g_Hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
        if (!g_Hwnd) return;

        HMENU bar = CreateMenu();

        HMENU file = CreatePopupMenu();
        add(file, CMD_FILE_NEW, L"New...\tCtrl+N");
        add(file, CMD_FILE_OPEN, L"Open...\tCtrl+O");
        add(file, CMD_FILE_SAVE, L"Save...\tCtrl+S");
        AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
        add(file, CMD_FILE_EXIT, L"Exit");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)file, L"File");

        g_EditMenu = CreatePopupMenu();
        add(g_EditMenu, CMD_EDIT_UNDO, L"Undo\tCtrl+Z / U");
        add(g_EditMenu, CMD_EDIT_FILL, L"Fill");
        add(g_EditMenu, CMD_EDIT_FILL_RANDOM, L"Fill Random");
        add(g_EditMenu, CMD_EDIT_DRAW, L"Draw");
        add(g_EditMenu, CMD_EDIT_DRAW_RANDOM, L"Draw Random");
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
        add(g_LayerMenu, CMD_LAYER_CLEAR, L"Clear");
        AppendMenuW(g_LayerMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)g_LayerMenu, L"Layer");

        HMENU map = CreatePopupMenu();
        add(map, CMD_MAP_CLEAR, L"Clear");
        add(map, CMD_MAP_RESIZE, L"ReSize...");
        add(map, CMD_MAP_FILL_EDGE, L"Fill Edge");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)map, L"Map");

        HMENU help = CreatePopupMenu();
        add(help, CMD_HELP_ABOUT, L"About MapEdit\tF1");
        AppendMenuW(bar, MF_POPUP, (UINT_PTR)help, L"Help");

        SetMenu(g_Hwnd, bar);
        SDL_SetWindowsMessageHook(WindowsMessageHook, nullptr);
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
        CheckMenuRadioItem(g_EditMenu, CMD_EDIT_FILL, CMD_EDIT_DRAW_RANDOM, command, MF_BYCOMMAND);
    }
}

#endif // _WIN32
