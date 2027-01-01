#include "Manager.h"

#include <algorithm>
#include <cmath>

#include "EditTools.h"
#include "MapFile.h"
#include "WinMenu.h"

namespace {
    constexpr int kSplitterWidth = 4;
    constexpr int kMinMapViewWidth = 64;
    constexpr int kStatusBarHeight = 22;
    constexpr int kMaxMapCells = 16 * 1024 * 1024;
    constexpr Uint64 kMenuClickGuardNs = 150ULL * 1000 * 1000;   // 150 ms

    const float kZoomSteps[] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f };

    bool pathExists(const std::string& path) {
        SDL_PathInfo info;
        return SDL_GetPathInfo(path.c_str(), &info);
    }

    std::string fileNameOnly(const std::string& path) {
        const size_t slash = path.find_last_of("/\\");
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    int drawModeCommand(int mode) {
        switch (mode) {
        case Manager::eFLOOD_FILL:         return CMD_EDIT_FILL;
        case Manager::eFLOOD_FILL_SHUFFLE: return CMD_EDIT_FILL_RANDOM;
        case Manager::eDRAW_SHUFFLE:       return CMD_EDIT_DRAW_RANDOM;
        case Manager::eLINE_JOINED:        return CMD_EDIT_LINE_JOINED;
        case Manager::eLINE_SOLID:         return CMD_EDIT_LINE_SOLID;
        case Manager::eWAYPOINT:           return CMD_EDIT_WAYPOINTS;
        default:                           return CMD_EDIT_DRAW;
        }
    }

    void SDLCALL fileDialogCallback(void* userdata, const char* const* filelist, int /*filter*/) {
        // May run on another thread: just hand the result to the main thread as an event.
        Manager& man = Singleton<Manager>::GetInstanceByRef();
        SDL_Event e;
        SDL_zero(e);
        e.type = man.m_FileEvent;
        e.user.code = (Sint32)(intptr_t)userdata;
        e.user.data1 = (filelist && filelist[0]) ? SDL_strdup(filelist[0]) : nullptr;
        SDL_PushEvent(&e);
    }
}

// ---------------------------------------------------------------------------------
// start up / shut down
// ---------------------------------------------------------------------------------

std::string Manager::resolvePath(const std::string& name) const {
    if (name.empty() || pathExists(name)) {
        return name;
    }
    // Fall back to the file name next to the program, then the working directory.
    const std::string file = fileNameOnly(name);
    if (const char* base = SDL_GetBasePath()) {
        const std::string candidate = std::string(base) + file;
        if (pathExists(candidate)) return candidate;
    }
    if (pathExists(file)) return file;
    return name;
}

SDL_Texture* Manager::createChecker(int scale) {
    SDL_Surface* surface = SDL_CreateSurface(scale * 2, scale * 2, SDL_PIXELFORMAT_RGBA32);
    if (!surface) return nullptr;
    const Uint32 dark = SDL_MapSurfaceRGBA(surface, 0x66, 0x66, 0x66, 0xff);
    const Uint32 light = SDL_MapSurfaceRGBA(surface, 0x99, 0x99, 0x99, 0xff);
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 2; ++x) {
            const SDL_Rect r = { x * scale, y * scale, scale, scale };
            SDL_FillSurfaceRect(surface, &r, ((x ^ y) & 1) ? light : dark);
        }
    }
    SDL_Texture* texture = SDL_CreateTextureFromSurface(m_Renderer, surface);
    SDL_DestroySurface(surface);
    if (texture) SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    return texture;
}

bool Manager::createCheckerTextures() {
    m_CheckerMap = createChecker(8);
    m_CheckerPicker = createChecker(16);
    return m_CheckerMap && m_CheckerPicker;
}

void Manager::setupPan() {
    const PanConfig& pan = m_Config.pan();
    auto is = [](const std::string& a, const char* b) { return SDL_strcasecmp(a.c_str(), b) == 0; };

    if (is(pan.key, "Shift"))     m_PanMods = SDL_KMOD_SHIFT;
    else if (is(pan.key, "Alt"))  m_PanMods = SDL_KMOD_ALT;
    else if (is(pan.key, "None")) m_PanMods = 0;
    else {
        m_PanMods = SDL_KMOD_CTRL;
        if (!is(pan.key, "Ctrl")) SDL_Log("Config: <Pan> Key '%s' unknown, using Ctrl", pan.key.c_str());
    }

    if (is(pan.button, "Left"))        m_PanButton = SDL_BUTTON_LEFT;
    else if (is(pan.button, "Middle")) m_PanButton = SDL_BUTTON_MIDDLE;
    else {
        m_PanButton = SDL_BUTTON_RIGHT;
        if (!is(pan.button, "Right")) SDL_Log("Config: <Pan> Button '%s' unknown, using Right", pan.button.c_str());
    }
}

void Manager::createCursors() {
    m_CursorPan = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
    m_CursorDefault = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
    m_CursorCrossHair = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    m_CursorResize = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
    m_CursorLocked = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NOT_ALLOWED);
    if (!m_CursorLocked) m_CursorLocked = m_CursorDefault;

    // The paint bucket cursor from the old editor.
    static const Uint8 data[30] = { 0 };
    static const Uint8 mask[30] = {
        0x06, 0x00, 0x1B, 0x80, 0x13, 0xC0, 0x27, 0x30, 0x37, 0x18,
        0x1B, 0x80, 0x2D, 0xCC, 0x76, 0xE6, 0xFA, 0xF6, 0x7C, 0xF6,
        0x7F, 0xE6, 0x3F, 0xC6, 0x1F, 0x86, 0x0F, 0x06, 0x02, 0x1F };
    m_CursorFloodFill = SDL_CreateCursor(data, mask, 16, 15, 7, 7);
    if (!m_CursorFloodFill) m_CursorFloodFill = m_CursorCrossHair;

    // Waypoint mode: a black ring and dot, edged in white so it shows on any tile.
    constexpr int kSize = 24;
    constexpr int kCentre = 11;
    Uint8 wpData[kSize * kSize / 8] = {};
    Uint8 wpMask[kSize * kSize / 8] = {};
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float r = std::hypot((float)(x - kCentre), (float)(y - kCentre));
            const bool black = std::fabs(r - 8.0f) <= 0.8f || r <= 1.6f;
            const bool edge = std::fabs(r - 8.0f) <= 1.9f || r <= 2.9f;
            const int index = y * (kSize / 8) + x / 8;
            const Uint8 bit = (Uint8)(0x80 >> (x % 8));
            if (black) wpData[index] |= bit;
            if (black || edge) wpMask[index] |= bit;
        }
    }
    m_CursorWaypoint = SDL_CreateCursor(wpData, wpMask, kSize, kSize, kCentre, kCentre);
    if (!m_CursorWaypoint) m_CursorWaypoint = m_CursorCrossHair;
}

bool Manager::init(const char* title, int appWidth, int appHeight) {

    SDL_Log("INIT");
    m_AppTitle = title;
    m_AppWidth = appWidth;
    m_AppHeight = appHeight;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init Error: %s", SDL_GetError());
        return false;
    }
    if (!TTF_Init()) {
        SDL_Log("TTF_Init Error: %s", SDL_GetError());
        return false;
    }

    const Uint32 events = SDL_RegisterEvents(3);
    if (events == 0) {
        SDL_Log("SDL_RegisterEvents failed");
        return false;
    }
    m_CommandEvent = events;
    m_FileEvent = events + 1;
    m_MenuEvent = events + 2;

    // ---- configuration (optional) ----
    if (!m_Config.load(resolvePath(m_ConfigPath))) {
        SDL_Log("No configuration file found (%s), using defaults", m_ConfigPath.c_str());
    }
    const ViewConfig& view = m_Config.view();
    m_PickerScale = std::max(1, view.pickerScale) * 1.0f;
    // MapScalePercent is the optional finer control, e.g. 150 = 150%
    const int percent = view.mapScalePercent.value_or(std::max(1, view.mapScale) * 100);
    m_MapScale = std::clamp(percent, 25, 800) / 100.0f;
    m_DefaultMapScale = m_MapScale;
    m_WheelTiles = std::max(1, view.wheelScrollTiles);
    m_NewMapAddLayers = m_Config.map().addLayers;

    // ---- window ----
    if (!SDL_CreateWindowAndRenderer(title, appWidth, appHeight, SDL_WINDOW_RESIZABLE, &m_Window, &m_Renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderDrawBlendMode(m_Renderer, SDL_BLENDMODE_BLEND);
    m_VSync = SDL_SetRenderVSync(m_Renderer, 1);

    setupPan();
    createCursors();
    if (!createCheckerTextures()) {
        SDL_Log("Couldn't create background textures: %s", SDL_GetError());
        return false;
    }

    // ---- fonts ----
    const std::string fontPath = resolvePath(m_Config.font().file);
    m_FontPath = fontPath;
    m_UIFontSize = (float)m_Config.font().uiSize;
    if (!m_Text.init(m_Renderer, fontPath, m_UIFontSize) ||
        !m_SmallText.init(m_Renderer, fontPath, (float)m_Config.font().size)) {
        showMessage("Map Editor", "Could not load the font '" + fontPath + "'.", true);
        return false;
    }

    // ---- tiles: the tile image ----
    const TileConfig& tiles = m_Config.tiles();
    const int tileW = std::max(1, tiles.width);
    const int tileH = std::max(1, tiles.height);
    m_TileSet = std::make_unique<TileSet>(tileW, tileH);

    if (!m_TileSet->addImage(m_Renderer, resolvePath(tiles.image))) {
        showMessage("Map Editor", "Could not load the tile image:\n" + tiles.image + "\n\n" + SDL_GetError() +
                    "\n\nSet <Tiles Image=...> in Configuration.xml.", true);
        return false;
    }

    m_ImageTileCount = m_TileSet->getTileCount();

    // ---- generated tiles go after the images ----
    for (const NumberConfig& n : m_Config.numbers()) {
        const int firstId = m_TileSet->getTileCount();
        const bool arrow = n.arrows > 0;
        m_NamedSets.push_back({ n.name, firstId, arrow ? 0 : n.from, arrow ? n.arrows : n.to - n.from + 1,
                                n.background });
        if (n.arrows > 0) {
            if (m_TileSet->addArrows(m_Renderer, n.arrows, n.blanks, n.start, n.clockwise, n.colour, n.background)) {
                SDL_Log("%d arrows are tile ids %d to %d", n.arrows, firstId, firstId + n.arrows - 1);
            }
        }
        else if (m_TileSet->addNumbers(m_Renderer, n.from, n.to, n.showPlus, n.colour, n.background)) {
            SDL_Log("Numbers %d to %d are tile ids %d to %d", n.from, n.to, firstId, m_TileSet->getTileCount() - 1);
        }
    }

    // Every id past the last real tile is a waypoint.
    m_Waypoints.baseValue = m_TileSet->getTileCount();
    m_Waypoints.counter = m_Waypoints.baseValue;

    // ---- map ----
    const int mapW = std::clamp(m_Config.map().width, 1, InputDialog::kMaxValue);
    const int mapH = std::clamp(m_Config.map().height, 1, InputDialog::kMaxValue);
    m_Map = std::make_unique<Map>();
    m_Map->setListener(&m_Undo);
    const LayerConfig* first = m_Config.layer(0);
    applyLayerConfig(*m_Map->addLayer(first ? first->name : "Layer1", m_TileSet.get(), mapW, mapH));

    // ---- views ----
    m_PickerColumns = m_TileSet->m_TileCols;
    m_TilePickerView = std::make_unique<TilesetView>(m_TileSet.get(), 0, 0, 100, 100, false, m_PickerScale);
    m_MapView = std::make_unique<MapView>(m_Map.get(), 0, 0, 100, 100, false, m_MapScale);
    m_MapView->m_Waypoints = &m_Waypoints;
    m_Player.fps = std::clamp(m_Config.anim().frameRate, 1, 60);
    m_MapView->m_Anim = &m_Player;
    m_MapView->m_Hits = &m_Hits;

    WinMenu::create(m_Window, m_CommandEvent, m_MenuEvent);
    SDL_SetWindowSize(m_Window, appWidth, appHeight);     // the menu bar took some of the client area
    layout();

    syncMenu();
    updateTitle();
    return true;
}

void Manager::shutdown() {
    // Everything that owns SDL objects has to go before SDL is shut down.
    m_Help.close();
    m_Dialog.close();
    m_MapView.reset();
    m_TilePickerView.reset();
    m_Map.reset();
    m_TileSet.reset();
    m_Text.shutdown();
    m_SmallText.shutdown();

    if (m_CheckerMap) { SDL_DestroyTexture(m_CheckerMap); m_CheckerMap = nullptr; }
    if (m_CheckerPicker) { SDL_DestroyTexture(m_CheckerPicker); m_CheckerPicker = nullptr; }
    if (m_Renderer) { SDL_DestroyRenderer(m_Renderer); m_Renderer = nullptr; }
    if (m_Window) { SDL_DestroyWindow(m_Window); m_Window = nullptr; }

    if (m_CursorFloodFill && m_CursorFloodFill != m_CursorCrossHair) SDL_DestroyCursor(m_CursorFloodFill);
    if (m_CursorWaypoint && m_CursorWaypoint != m_CursorCrossHair) SDL_DestroyCursor(m_CursorWaypoint);
    m_CursorWaypoint = nullptr;
    if (m_CursorDefault) SDL_DestroyCursor(m_CursorDefault);
    if (m_CursorCrossHair) SDL_DestroyCursor(m_CursorCrossHair);
    if (m_CursorResize) SDL_DestroyCursor(m_CursorResize);
    if (m_CursorLocked && m_CursorLocked != m_CursorDefault) SDL_DestroyCursor(m_CursorLocked);
    if (m_CursorPan) SDL_DestroyCursor(m_CursorPan);
    m_CursorPan = nullptr;
    m_CursorDefault = m_CursorCrossHair = m_CursorFloodFill = m_CursorResize = m_CursorLocked = m_CursorCurrent = nullptr;

    if (TTF_WasInit()) TTF_Quit();
    SDL_Quit();
}

// The picker sits on the right, then the splitter, then the map fills the rest.
void Manager::layout() {
    SDL_GetWindowSize(m_Window, &m_AppWidth, &m_AppHeight);

    const float tilePx = m_TileSet->m_TilePixelWidth * m_PickerScale;
    const int maxCols = std::max(1, (int)((m_AppWidth - kMinMapViewWidth - kSplitterWidth) / tilePx));
    m_PickerColumns = std::clamp(m_PickerColumns, 1, maxCols);
    const float pickerW = m_PickerColumns * tilePx;

    m_TilePickerView->m_Frame->area = { m_AppWidth - pickerW, 0, pickerW, (float)m_AppHeight };
    m_MapView->m_Frame->area = { 0, 0, m_AppWidth - pickerW - kSplitterWidth, (float)m_AppHeight };

    m_TilePickerView->relayout();
    m_MapView->clampScroll();
}

SDL_FRect Manager::splitterRect() const {
    const SDL_FRect& map = m_MapView->m_Frame->area;
    return { map.x + map.w, 0, (float)kSplitterWidth, (float)m_AppHeight };
}

bool Manager::mouseInMap() const {
    return m_MouseInWindow && m_MapView->m_Frame->contains(m_MouseX, m_MouseY);
}

bool Manager::mouseInPicker() const {
    return m_MouseInWindow && m_TilePickerView->m_Frame->contains(m_MouseX, m_MouseY);
}

void Manager::setPickerColumnsFromMouse(float mouseX) {
    const float tilePx = m_TileSet->m_TilePixelWidth * m_PickerScale;
    m_PickerColumns = std::max(1, (int)((m_AppWidth - mouseX) / tilePx));
    layout();
}

// ---------------------------------------------------------------------------------
// events
// ---------------------------------------------------------------------------------

SDL_AppResult Manager::handleEvent(SDL_Event* e) {

    if (e->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS;
    }

    // custom events first (menu commands, file dialog results)
    if (e->type == m_CommandEvent) {
        executeCommand(e->user.code);
        return m_ShutDown ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
    }
    if (e->type == m_FileEvent) {
        onFileDialogResult(*e);
        return SDL_APP_CONTINUE;
    }

    // The help window is a second window: its events are its own and must never reach the editor.
    // Closing the editor window quits even while the help window is still open.
    if (m_Help.isOpen() && HelpWindow::eventWindowID(*e) == m_Help.getWindowID()) {
        m_Help.handleEvent(*e);
        return SDL_APP_CONTINUE;
    }
    if (e->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e->window.windowID == SDL_GetWindowID(m_Window)) {
        return SDL_APP_SUCCESS;
    }

    // A menu opened or closed (Windows).  Never let a menu click count as a paint click:
    // drop whatever was being dragged, ignore presses while the menu is up, and for a moment after
    // it closes (the click that dismisses a menu can arrive as an ordinary mouse press afterwards).
    if (e->type == m_MenuEvent) {
        m_MenuActive = (e->user.code != 0);
        cancelInteraction();
        m_MouseInWindow = false;
        if (!m_MenuActive) {
            m_IgnoreMouseDownUntil = SDL_GetTicksNS() + kMenuClickGuardNs;
        }
        return SDL_APP_CONTINUE;
    }

    switch (e->type) {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        cancelInteraction();
        return SDL_APP_CONTINUE;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        layout();
        return SDL_APP_CONTINUE;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        m_MouseInWindow = false;
        return SDL_APP_CONTINUE;
    case SDL_EVENT_WINDOW_MOUSE_ENTER:
        m_MouseInWindow = true;
        return SDL_APP_CONTINUE;
    }

    // While a dialog is open it gets everything else.
    if (m_Dialog.isOpen()) {
        const InputDialog::Result result = m_Dialog.handleEvent(*e);
        if (result == InputDialog::Result::Ok) {
            onDialogOk();
        }
        else if (result == InputDialog::Result::Cancel) {
            m_Dialog.close();
            m_DialogPurpose = DialogPurpose::None;
        }
        return SDL_APP_CONTINUE;
    }

    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:            onKeyDown(*e); updateCursor(); break;
    case SDL_EVENT_KEY_UP:              updateCursor(); break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:   onMouseDown(*e); break;
    case SDL_EVENT_MOUSE_MOTION:        onMouseMotion(*e); break;
    case SDL_EVENT_MOUSE_BUTTON_UP:     onMouseUp(*e); break;
    case SDL_EVENT_MOUSE_WHEEL:         onMouseWheel(*e); break;
    }
    return m_ShutDown ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
}

void Manager::onKeyDown(const SDL_Event& e) {
    const SDL_Keycode key = e.key.key;
    const bool ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
    const bool repeat = e.key.repeat;

    if (ctrl) {
        if (repeat) return;
        switch (key) {
        case SDLK_N: executeCommand(CMD_FILE_NEW); break;
        case SDLK_H: executeCommand(CMD_FILE_NEW_HITMAP); break;
        case SDLK_O: executeCommand(CMD_FILE_OPEN); break;
        case SDLK_S: executeCommand(CMD_FILE_SAVE); break;
        case SDLK_Z: executeCommand(CMD_EDIT_UNDO); break;
        case SDLK_0: case SDLK_KP_0: executeCommand(CMD_VIEW_ZOOM_RESET); break;
        case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: executeCommand(CMD_VIEW_ZOOM_IN); break;
        case SDLK_MINUS: case SDLK_KP_MINUS: executeCommand(CMD_VIEW_ZOOM_OUT); break;
        }
        return;
    }

    switch (key) {
    // arrows scroll whichever view the mouse is over (key repeat gives the continuous scroll)
    case SDLK_UP:    scrollHoveredView(0, -1); return;
    case SDLK_DOWN:  scrollHoveredView(0, 1); return;
    case SDLK_LEFT:  scrollHoveredView(-1, 0); return;
    case SDLK_RIGHT: scrollHoveredView(1, 0); return;
    }

    if (repeat) return;

    switch (key) {
    case SDLK_ESCAPE:
        if (m_Interaction == Interaction::Line) {
            cancelInteraction();
        }
        if (m_CutMode) {
            m_CutMode = false;
            m_MapView->m_HasHighlight = false;
            m_Interaction = Interaction::None;
            updateCursor();
        }
        break;
    case SDLK_SPACE: {
        if (MapDataLayer* layer = m_Map->current()) {
            layer->visible = !layer->visible;
            checkWaypointLayer();
            syncMenu();
            updateTitle();
        }
        break;
    }
    case SDLK_K:
        setLayerLocked(!m_Map->current()->locked);
        break;
    case SDLK_P: executeCommand(CMD_BRUSH_PICK); break;
    case SDLK_L: executeCommand(CMD_EDIT_LINE_JOINED); break;
    case SDLK_M: executeCommand(CMD_EDIT_PATTERN); break;
    case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: executeCommand(CMD_VIEW_ZOOM_IN); break;
    case SDLK_MINUS: case SDLK_KP_MINUS: executeCommand(CMD_VIEW_ZOOM_OUT); break;
    case SDLK_U: executeCommand(CMD_EDIT_UNDO); break;
    case SDLK_N:
        leaveWaypointMode();
        // step the left brush on to the next tile id(s) - handy for browsing the tile set
        if (!m_Brush[0].empty()) {
            m_Brush[0].increment(1);
            m_TilePickerView->clearSelection(false);
        }
        break;
    case SDLK_W: waypointCommand(0); break;         // place new
    case SDLK_E: waypointCommand(1); break;         // move existing
    case SDLK_T: executeCommand(CMD_EDIT_PATH_COUNTER); break;   // create increment count path
    case SDLK_Q: toggleWaypointMode(); break;
    case SDLK_F1: executeCommand(CMD_HELP_HELP); break;
    case SDLK_F5: executeCommand(CMD_ANIM_PLAY); break;
    case SDLK_F6: executeCommand(CMD_ANIM_SLOWER); break;
    case SDLK_F7: executeCommand(CMD_ANIM_FASTER); break;
    case SDLK_F8: executeCommand(CMD_ANIM_LOAD); break;
    case SDLK_F9: executeCommand(CMD_HITS_OFF + (m_Hits.mode + 1) % 3); break;
    case SDLK_F11:
        SDL_SetWindowFullscreen(m_Window, !(SDL_GetWindowFlags(m_Window) & SDL_WINDOW_FULLSCREEN));
        break;
    default:
        if (key >= SDLK_1 && key <= SDLK_9) {
            selectLayer((int)(key - SDLK_1));
        }
        break;
    }
}

void Manager::onMouseDown(const SDL_Event& e) {
    m_MouseX = e.button.x;
    m_MouseY = e.button.y;
    m_MouseInWindow = true;

    const Uint8 button = e.button.button;
    const bool paintButton = button == SDL_BUTTON_LEFT || button == SDL_BUTTON_RIGHT;
    if ((!paintButton && button != m_PanButton) || m_Interaction != Interaction::None) {
        return;
    }
    const Uint64 when = e.button.timestamp ? e.button.timestamp : SDL_GetTicksNS();
    if (m_MenuActive || when <= m_IgnoreMouseDownUntil) {
        return;             // this press belongs to a menu, not the editor
    }
    m_InteractionButton = button;

    // drag the map about (works on locked layers too, it draws nothing)
    if (button == m_PanButton && panKeyDown() && mouseInMap()) {
        m_Interaction = Interaction::Pan;
        m_PanFrom = { m_MouseX, m_MouseY };
        m_PanScroll = m_MapView->m_Frame->scrollOffset;
        updateCursor();
        return;
    }
    if (!paintButton) return;
    const int side = (button == SDL_BUTTON_RIGHT) ? 1 : 0;
    m_InteractionSide = side;

    // drag the splitter to change how wide the tile picker is
    const SDL_FRect split = splitterRect();
    if (button == SDL_BUTTON_LEFT && m_MouseX >= split.x && m_MouseX < split.x + split.w) {
        m_Interaction = Interaction::Splitter;
        updateCursor();
        return;
    }

    // tile picker: drag out a rectangle of tiles, it becomes the left or right brush
    if (mouseInPicker()) {
        leaveWaypointMode();            // choosing tiles means drawing again
        m_Interaction = Interaction::Picker;
        m_ActiveBrush = side;
        m_TilePickerView->beginMarkingArea((int)m_MouseX, (int)m_MouseY);
        m_TilePickerView->updateMarkingArea((int)m_MouseX, (int)m_MouseY, &m_Brush[side], side == 1);
        updateTitle();
        return;
    }

    if (mouseInMap()) {
        const SDL_Point cell = m_MapView->screenToCell(m_MouseX, m_MouseY);

        if (m_CutMode) {
            // "Pick Brush": drag over the current layer to turn that area into a brush
            m_Interaction = Interaction::Cut;
            m_CutStart = {
                std::clamp(cell.x, 0, m_Map->current()->getWidth() - 1),
                std::clamp(cell.y, 0, m_Map->current()->getHeight() - 1) };
            updateCutHighlight(cell);
            return;
        }

        if (m_DrawMode == eWAYPOINT) {
            if (button == SDL_BUTTON_LEFT) beginWaypointPress(cell);
            return;             // no brush painting in this mode
        }

        if (!isEditable(m_Map->current())) {
            return;             // locked layer: say so, don't start a stroke
        }

        m_ActiveBrush = side;
        if (m_Brush[side].empty()) {
            return;
        }

        if (isLineMode()) {
            // rubber band: nothing is drawn until the button is released
            m_Interaction = Interaction::Line;
            m_LineStart = m_LineEnd = cell;
            return;
        }

        MapDataLayer* layer = m_Map->current();
        m_Undo.beginStroke(layer);
        applyBrushAt(cell.x, cell.y);

        if (isFillMode()) {
            m_Undo.endStroke();             // fills happen once per click
            if (m_DrawMode == eFLOOD_FILL_SHUFFLE) {
                setDrawMode(eDRAW);         // random fill is one shot, like the old editor
            }
            return;
        }
        m_Interaction = Interaction::Draw;
        m_LastCell = cell;
        updateTitle();
    }
}

void Manager::onMouseMotion(const SDL_Event& e) {
    m_MouseX = e.motion.x;
    m_MouseY = e.motion.y;
    m_MouseInWindow = true;

    switch (m_Interaction) {
    case Interaction::Pan: {
        // the map follows the mouse, a whole tile at a time
        const SDL_FRect tile = m_MapView->cellToScreen(0, 0);
        SDL_Point& scroll = m_MapView->m_Frame->scrollOffset;
        scroll.x = m_PanScroll.x - (int)std::lround((m_MouseX - m_PanFrom.x) / tile.w);
        scroll.y = m_PanScroll.y - (int)std::lround((m_MouseY - m_PanFrom.y) / tile.h);
        m_MapView->clampScroll();
        break;
    }
    case Interaction::Splitter:
        setPickerColumnsFromMouse(m_MouseX);
        break;
    case Interaction::Picker:
        m_TilePickerView->updateMarkingArea((int)m_MouseX, (int)m_MouseY, &m_Brush[m_InteractionSide], m_InteractionSide == 1);
        break;
    case Interaction::Cut:
        updateCutHighlight(m_MapView->screenToCell(m_MouseX, m_MouseY));
        break;
    case Interaction::Line:
        m_LineEnd = m_MapView->screenToCell(m_MouseX, m_MouseY);
        break;
    case Interaction::Waypoint:
        dragWaypoint(m_MapView->screenToCell(m_MouseX, m_MouseY));
        break;
    case Interaction::Draw: {
        const SDL_Point cell = m_MapView->screenToCell(m_MouseX, m_MouseY);
        if (cell.x != m_LastCell.x || cell.y != m_LastCell.y) {
            // stamp every cell in between so fast mouse movement leaves no gaps
            EditTools::forEachCellOnLine(m_LastCell.x, m_LastCell.y, cell.x, cell.y,
                [this](int x, int y) { applyBrushAt(x, y); });
            m_LastCell = cell;
        }
        break;
    }
    default:
        break;
    }
    updateCursor();
}

void Manager::onMouseUp(const SDL_Event& e) {
    m_MouseX = e.button.x;
    m_MouseY = e.button.y;
    if (e.button.button != m_InteractionButton || m_Interaction == Interaction::None) {
        return;
    }

    switch (m_Interaction) {
    case Interaction::Picker:
        m_TilePickerView->updateMarkingArea((int)m_MouseX, (int)m_MouseY, &m_Brush[m_InteractionSide], m_InteractionSide == 1);
        updateTitle();
        break;
    case Interaction::Cut:
        finishCut();
        break;
    case Interaction::Draw:
        m_Undo.endStroke();
        break;
    case Interaction::Line:
        m_LineEnd = m_MapView->screenToCell(m_MouseX, m_MouseY);
        commitLine();
        break;
    case Interaction::Waypoint:
        dragWaypoint(m_MapView->screenToCell(m_MouseX, m_MouseY));
        endWaypointPress();
        break;
    default:
        break;
    }
    m_Interaction = Interaction::None;
    updateCursor();
}

void Manager::onMouseWheel(const SDL_Event& e) {
    const int notches = (int)std::lround(e.wheel.y);
    if (notches == 0) return;
    const SDL_Keymod mods = SDL_GetModState();
    if ((mods & SDL_KMOD_CTRL) != 0) {
        for (int i = 0; i < std::abs(notches); ++i) zoom(notches > 0 ? 1 : -1);
        return;
    }
    const bool shift = (mods & SDL_KMOD_SHIFT) != 0;
    const int amount = -notches * m_WheelTiles;       // wheel up = scroll towards the top/left
    if (shift) scrollHoveredView(amount, 0);
    else       scrollHoveredView(0, amount);
}

void Manager::scrollHoveredView(int dx, int dy) {
    if (mouseInPicker()) {
        m_TilePickerView->scroll(dy);
    }
    else if (mouseInMap()) {
        m_MapView->scroll(dx, dy);
    }
}

void Manager::updateCutHighlight(SDL_Point cell) {
    MapDataLayer* layer = m_Map->current();
    cell.x = std::clamp(cell.x, 0, layer->getWidth() - 1);
    cell.y = std::clamp(cell.y, 0, layer->getHeight() - 1);
    const int x0 = std::min(m_CutStart.x, cell.x);
    const int y0 = std::min(m_CutStart.y, cell.y);
    m_MapView->m_Highlight = { x0, y0, std::abs(cell.x - m_CutStart.x) + 1, std::abs(cell.y - m_CutStart.y) + 1 };
    m_MapView->m_HasHighlight = true;
}

void Manager::finishCut() {
    const SDL_Rect r = m_MapView->m_Highlight;
    if (m_MapView->m_HasHighlight && r.w > 0 && r.h > 0) {
        m_Brush[m_InteractionSide].copyFromMapLayer(*m_Map->current(), r.x, r.y, r.w, r.h);
        m_TilePickerView->clearSelection(m_InteractionSide == 1);
        m_ActiveBrush = m_InteractionSide;
    }
    m_MapView->m_HasHighlight = false;
    m_CutMode = false;
    updateTitle();
}

void Manager::applyBrushAt(int cx, int cy) {
    TileClipboard& brush = activeBrush();
    MapDataLayer* layer = m_Map->current();
    if (brush.empty() || !layer) return;

    switch (m_DrawMode) {
    case eDRAW:
        stampAt(cx, cy, false);
        break;
    case eDRAW_SHUFFLE:
        stampAt(cx, cy, true);
        break;
    case eFLOOD_FILL:
        EditTools::floodFill(*layer, cx, cy, brush, false, m_Rng);
        break;
    case eFLOOD_FILL_SHUFFLE:
        EditTools::floodFill(*layer, cx, cy, brush, true, m_Rng);
        break;
    case eLINE_JOINED:
    case eLINE_SOLID:
        break;              // lines are drawn when the button is released, see commitLine()
    case eWAYPOINT:
        break;              // no brush, see beginWaypointPress()
    }
}

// One stamp of the brush.  Normally the whole brush, centred on the cell.  With "Brush As Pattern"
// the brush is a repeating mask instead: just this one cell is painted, with the tile the mask
// has at this spot of the map (or a random tile of the brush for the random mode).
void Manager::stampAt(int cx, int cy, bool randomise) {
    TileClipboard& brush = activeBrush();
    MapDataLayer* layer = m_Map->current();
    if (brush.empty() || !layer) return;

    if (m_BrushAsMask) {
        const int id = randomise ? brush.sampleRandom(m_Rng) : brush.sample(cx, cy);
        if (id >= 0) layer->set(cx, cy, id);
        return;
    }
    if (randomise) brush.shuffle(m_Rng);
    brush.pasteCentered(*layer, cx, cy);
}

// Where the brush is stamped along a straight line.
//  Joined : brushes are chained end to end along the long axis of the line, so a 3 wide
//           brush gives 3 wide pieces that touch rather than smear over each other.
//  Overlap: a stamp on every cell (a thick continuous line).
// A pattern mask paints single cells, so it always has a stamp on every cell.
std::vector<SDL_Point> Manager::lineStampPositions(SDL_Point from, SDL_Point to, const TileClipboard& brush) const {
    std::vector<SDL_Point> cells;
    cells.push_back(from);
    EditTools::forEachCellOnLine(from.x, from.y, to.x, to.y, [&cells](int x, int y) { cells.push_back({ x, y }); });

    int spacing = 1;
    if (m_DrawMode == eLINE_JOINED && !m_BrushAsMask && !brush.empty()) {
        const bool horizontal = std::abs(to.x - from.x) >= std::abs(to.y - from.y);
        spacing = std::max(1, horizontal ? brush.width : brush.height);
    }

    std::vector<SDL_Point> stamps;
    for (size_t i = 0; i < cells.size(); i += (size_t)spacing) {
        stamps.push_back(cells[i]);
    }
    return stamps;
}

void Manager::commitLine() {
    MapDataLayer* layer = m_Map->current();
    if (!layer || activeBrush().empty()) return;
    UndoScope scope(m_Undo, layer);
    for (const SDL_Point& p : lineStampPositions(m_LineStart, m_LineEnd, activeBrush())) {
        stampAt(p.x, p.y, false);
    }
}

// Stop whatever the mouse was in the middle of without applying it (menu opened, window lost focus, Esc).
void Manager::cancelInteraction() {
    switch (m_Interaction) {
    case Interaction::Draw:
    case Interaction::Waypoint:
        m_Undo.endStroke();             // keep what was done so far as one undo step
        break;
    case Interaction::Cut:
        m_MapView->m_HasHighlight = false;
        break;
    default:
        break;
    }
    m_Interaction = Interaction::None;
    updateCursor();
}

void Manager::zoom(int direction) {
    const float current = m_MapView->getScale();
    float next = current;
    if (direction == 0) {
        next = m_DefaultMapScale;
    }
    else if (direction > 0) {
        for (float s : kZoomSteps) { if (s > current + 0.001f) { next = s; break; } }
    }
    else {
        for (int i = (int)(sizeof(kZoomSteps) / sizeof(kZoomSteps[0])) - 1; i >= 0; --i) {
            if (kZoomSteps[i] < current - 0.001f) { next = kZoomSteps[i]; break; }
        }
    }
    if (std::fabs(next - current) < 0.001f) {
        return;
    }
    // zoom around the mouse if it is over the map, otherwise around the middle of the view
    const SDL_FRect& area = m_MapView->m_Frame->area;
    const float ax = mouseInMap() ? m_MouseX : area.x + area.w * 0.5f;
    const float ay = mouseInMap() ? m_MouseY : area.y + area.h * 0.5f;
    m_MapView->setScale(next, ax, ay);
}

void Manager::toggleBrushAsMask() {
    m_BrushAsMask = !m_BrushAsMask;
    syncMenu();
}

// ---------------------------------------------------------------------------------
// commands
// ---------------------------------------------------------------------------------

void Manager::executeCommand(int command) {

    if (command == CMD_FILE_EXIT) {
        m_ShutDown = true;
        return;
    }
    if (m_Dialog.isOpen()) {
        return;             // modal: ignore menu clicks until the dialog is closed
    }

    if (command >= CMD_LAYER_SELECT_BASE && command < CMD_LAYER_SELECT_BASE + Map::kMaxLayers) {
        selectLayer(command - CMD_LAYER_SELECT_BASE);
        return;
    }

    if (command >= CMD_ANIM_RATE_BASE && command < CMD_ANIM_RATE_BASE + kAnimRateCount) {
        setAnimRate(kAnimRates[command - CMD_ANIM_RATE_BASE]);
        return;
    }

    switch (command) {
    case CMD_ANIM_LOAD:   showAnimDialog(); break;
    case CMD_HITS_OFF:
    case CMD_HITS_COLOURS:
    case CMD_HITS_SHADED:
        setHitMode((HitOverlay::Mode)(command - CMD_HITS_OFF));
        break;
    case CMD_ANIM_PLAY:
        if (!m_Player.isLoaded()) {
            showStatus("Load a hit map first (Anim menu or F8)");
            break;
        }
        m_Player.playing = !m_Player.playing;
        m_Player.rewind();
        showStatus(m_Player.playing ? "Animation playing" : "Animation stopped");
        syncMenu();
        break;
    case CMD_ANIM_FASTER:
        for (int rate : kAnimRates) {
            if (rate > m_Player.fps) { setAnimRate(rate); break; }
        }
        break;
    case CMD_ANIM_SLOWER:
        for (int i = kAnimRateCount - 1; i >= 0; --i) {
            if (kAnimRates[i] < m_Player.fps) { setAnimRate(kAnimRates[i]); break; }
        }
        break;
    case CMD_FILE_NEW: {
        m_DialogPurpose = DialogPurpose::NewMap;
        m_Dialog.open(m_Window, "Create a New Map", "Create Map", {
            { "Width:",  std::to_string(m_Map->getWidth()) },
            { "Height:", std::to_string(m_Map->getHeight()) } }, {
            { "Add the " + std::to_string(configuredLayerCount()) + " configured layers", m_NewMapAddLayers } });
        break;
    }
    case CMD_FILE_NEW_HITMAP: createHitMap(); break;
    case CMD_FILE_OPEN:  showOpenDialog(); break;
    case CMD_FILE_SAVE:  showSaveDialog(); break;

    case CMD_EDIT_UNDO:        undo(); break;
    case CMD_EDIT_FILL:        setDrawMode(eFLOOD_FILL); break;
    case CMD_EDIT_FILL_RANDOM: setDrawMode(eFLOOD_FILL_SHUFFLE); break;
    case CMD_EDIT_DRAW:        setDrawMode(eDRAW); break;
    case CMD_EDIT_DRAW_RANDOM: setDrawMode(eDRAW_SHUFFLE); break;
    case CMD_EDIT_LINE_JOINED: setDrawMode(eLINE_JOINED); break;
    case CMD_EDIT_LINE_SOLID:  setDrawMode(eLINE_SOLID); break;
    case CMD_EDIT_PATTERN:     leaveWaypointMode(); toggleBrushAsMask(); break;
    case CMD_EDIT_WAYPOINTS:   enterWaypointMode(); break;
   // case CMD_EDIT_PATH_COUNTER: fillPathCounter(); break;

    case CMD_VIEW_ZOOM_IN:     zoom(1); break;
    case CMD_VIEW_ZOOM_OUT:    zoom(-1); break;
    case CMD_VIEW_ZOOM_RESET:  zoom(0); break;

    case CMD_BRUSH_PICK:
        leaveWaypointMode();
        m_CutMode = true;
        updateCursor();
        break;
    case CMD_BRUSH_SHUFFLE_LEFT:
        leaveWaypointMode();
        m_Brush[0].shuffle(m_Rng);
        m_ActiveBrush = 0;
        m_TilePickerView->clearSelection(false);
        break;
    case CMD_BRUSH_SHUFFLE_RIGHT:
        leaveWaypointMode();
        m_Brush[1].shuffle(m_Rng);
        m_ActiveBrush = 1;
        m_TilePickerView->clearSelection(true);
        break;

    case CMD_LAYER_ADD:    addLayer(); break;
    case CMD_LAYER_REMOVE: removeLayer(); break;
    case CMD_LAYER_HIDE:
        m_Map->current()->visible = false;
        checkWaypointLayer();
        syncMenu();
        updateTitle();
        break;
    case CMD_LAYER_SHOW:
        m_Map->current()->visible = true;
        syncMenu();
        updateTitle();
        break;
    case CMD_LAYER_LOCK:   setLayerLocked(true); break;
    case CMD_LAYER_UNLOCK: setLayerLocked(false); break;
    case CMD_LAYER_CLEAR:  clearCurrentLayer(); break;

    case CMD_MAP_CLEAR:    clearWholeMap(); break;
    case CMD_MAP_RESIZE: {
        m_DialogPurpose = DialogPurpose::ResizeMap;
        m_Dialog.open(m_Window, "Pick a new Map Size", "Resize Map", {
            { "Width:",  std::to_string(m_Map->getWidth()) },
            { "Height:", std::to_string(m_Map->getHeight()) } });
        break;
    }
    case CMD_MAP_FILL_EDGE: leaveWaypointMode(); fillEdge(); break;

    case CMD_HELP_HELP:
        m_Help.open(m_Window, m_FontPath, m_UIFontSize);
        break;
    case CMD_HELP_ABOUT:   showAbout(); break;
    }
}

void Manager::onDialogOk() {
    const int w = m_Dialog.getValue(0);
    const int h = m_Dialog.getValue(1);
    if (w < 1 || h < 1 || (long long)w * h > kMaxMapCells) {
        return;             // keep the dialog open until the numbers make sense
    }
    const DialogPurpose purpose = m_DialogPurpose;
    const bool addLayers = m_Dialog.getChecked(0);
    m_Dialog.close();
    m_DialogPurpose = DialogPurpose::None;

    if (purpose == DialogPurpose::NewMap) {
        m_NewMapAddLayers = addLayers;      // remembered for next time
        createNewMap(w, h, addLayers);
    }
    else if (purpose == DialogPurpose::ResizeMap) resizeMap(w, h);
}

void Manager::setDrawMode(DrawMode mode) {
    cancelInteraction();
    if (m_DrawMode == eWAYPOINT && mode != eWAYPOINT) {
        returnCarriedWaypoint();
    }
    m_DrawMode = mode;
    syncMenu();
    updateCursor();
}

void Manager::undo() {
    if (m_Interaction == Interaction::Waypoint) cancelInteraction();
    if (m_Undo.undo()) {
        recalcWaypointCounter();
    }
}

void Manager::selectLayer(int index) {
    if (index < 0 || index >= m_Map->layerCount()) {
        return;
    }
    if (m_Interaction == Interaction::Waypoint) cancelInteraction();
    m_Undo.endStroke();
    m_Map->currentLayer = index;
    checkWaypointLayer();
    syncMenu();
    updateTitle();
}

void Manager::addLayer() {
    if (m_Map->layerCount() >= Map::kMaxLayers) {
        showMessage("Warning", "No more room for another layer, 9 is the limit", true);
        return;
    }
    // Prefer the next name from the configuration that is not already in use.
    std::string name;
    for (int i = 0; i < Map::kMaxLayers && name.empty(); ++i) {
        const int index = (m_Map->layerCount() + i) % Map::kMaxLayers;
        const LayerConfig* candidate = m_Config.layer(index);
        if (candidate && !m_Map->findLayer(candidate->name)) {
            name = candidate->name;
        }
    }
    if (name.empty()) {
        name = "Layer" + std::to_string(m_Map->layerCount() + 1);
    }
    MapDataLayer& layer = *m_Map->addLayer(name, m_TileSet.get(), m_Map->getWidth(), m_Map->getHeight());
    applyLayerConfig(layer);
    m_Map->currentLayer = m_Map->layerCount() - 1;
    checkWaypointLayer();
    syncMenu();
    updateTitle();
}

void Manager::removeLayer() {
    if (m_Map->currentLayer == 0) {
        showMessage("Warning", "The first layer can not be removed", true);
        return;
    }
    if (!isEditable(m_Map->current())) {
        return;                 // unlock it first, removing is destructive
    }
    m_Undo.clear();
    m_Map->removeLayer(m_Map->currentLayer);
    recalcWaypointCounter();
    checkWaypointLayer();
    syncMenu();
    updateTitle();
}

// "Layer > Clear" / "Map > Clear Current Layer": only the current layer, back to what a fresh layer
// holds (tile 0 for the first layer, the transparent block, tile 1, for the others).
void Manager::clearCurrentLayer() {
    MapDataLayer* layer = m_Map->current();
    if (!isEditable(layer)) {
        return;
    }
    {
        UndoScope scope(m_Undo, layer);
        layer->fill(layer->m_ClearValue);
    }
    recalcWaypointCounter();
}

// "Map > Clear All Layers": every layer that is not locked, undone together in one step.
void Manager::clearWholeMap() {
    std::string skipped;
    {
        UndoGroup group(m_Undo);
        for (auto& layer : m_Map->layers) {
            if (layer->locked) {
                skipped += (skipped.empty() ? "" : ", ") + layer->name;
                continue;
            }
            UndoScope scope(m_Undo, layer.get());
            layer->fill(layer->m_ClearValue);
        }
    }
    recalcWaypointCounter();
    if (!skipped.empty()) {
        showStatus("Locked layers were left alone: " + skipped);
    }
}

void Manager::fillEdge() {
    MapDataLayer* layer = m_Map->current();
    if (!isEditable(layer)) {
        return;
    }
    const int value = m_Brush[0].empty() ? 0 : std::max(0, m_Brush[0].get(0, 0));
    UndoScope scope(m_Undo, layer);
    layer->fillEdge(value);
}

// With addConfiguredLayers every enabled <Layer> in Configuration.xml is created up front.
void Manager::createNewMap(int w, int h, bool addConfiguredLayers) {
    m_Undo.clear();
    m_Map->layers.clear();
    m_Map->currentLayer = 0;
    const LayerConfig* first = m_Config.layer(0);
    applyLayerConfig(*m_Map->addLayer(first ? first->name : "Layer1", m_TileSet.get(), w, h));

    if (addConfiguredLayers) {
        for (int i = 1; i < Map::kMaxLayers; ++i) {
            const LayerConfig* config = m_Config.layer(i);
            if (config && !m_Map->findLayer(config->name)) {
                applyLayerConfig(*m_Map->addLayer(config->name, m_TileSet.get(), w, h));
            }
        }
    }

    m_Map->name.clear();
    m_CurrentFile.clear();
    m_MapView->m_Frame->scrollOffset = { 0, 0 };
    m_MapView->clampScroll();
    recalcWaypointCounter();
    checkWaypointLayer();
    syncMenu();
    updateTitle();
}

// Tile id for a <HitMap> fill, "Empty" or "SetName:value".
int Manager::hitMapFill(const std::string& fill) const {
    constexpr int kEmpty = 1;                   // the transparent block
    if (fill == "Empty") return kEmpty;

    const size_t colon = fill.rfind(':');
    if (colon != std::string::npos) {
        const int value = SDL_atoi(fill.c_str() + colon + 1);
        for (const NamedSet& set : m_NamedSets) {
            const int offset = value - set.from;
            if (set.name == fill.substr(0, colon) && offset >= 0 && offset < set.count) {
                return set.firstId + offset;
            }
        }
    }
    SDL_Log("HitMap: no generated tile '%s', leaving the layer empty", fill.c_str());
    return kEmpty;
}

// A map the shape of the tile image: every tile in order, then hit and animation layers.
// Nothing is written to disk until Save.
void Manager::createHitMap() {
    const HitMapConfig& config = m_Config.hitMap();
    const int w = m_TileSet->m_TileCols;
    const int h = w > 0 ? m_ImageTileCount / w : 0;
    if (w < 1 || h < 1) return;

    cancelInteraction();
    m_Undo.clear();
    m_Map->layers.clear();

    auto add = [&](const std::string& name) {
        MapDataLayer* layer = m_Map->addLayer(name, m_TileSet.get(), w, h);
        applyLayerConfig(*layer);
        return layer;
    };
    MapDataLayer* tiles = add(config.tileLayer);
    MapDataLayer* hit = add(config.hitLayer);
    MapDataLayer* anim = add(config.animLayer);

    const int hitId = hitMapFill(config.hitFill);
    const int animId = hitMapFill(config.animFill);
    for (int i = 0; i < w * h; ++i) {
        tiles->setByIndexNoUndo(i, i);
        hit->setByIndexNoUndo(i, hitId);
        anim->setByIndexNoUndo(i, animId);
    }

    m_Map->currentLayer = 1;                    // ready to paint hits
    m_CurrentFile = resolvePath(config.file);   // Save starts here
    m_Map->name = fileNameOnly(m_CurrentFile);
    m_MapView->m_Frame->scrollOffset = { 0, 0 };
    m_MapView->clampScroll();
    recalcWaypointCounter();
    checkWaypointLayer();
    syncMenu();
    updateTitle();
}

// ---- animation ----

void Manager::setAnimRate(int fps) {
    m_Player.fps = fps;
    showStatus("Animation " + std::to_string(fps) + " fps");
    syncMenu();
}

void Manager::setHitMode(HitOverlay::Mode mode) {
    if (!m_Hits.isLoaded()) {
        showStatus("Load a hit map first (Anim menu or F8)");
        return;
    }
    m_Hits.mode = mode;
    static const char* names[] = { "off", "colours", "shaded by number" };
    showStatus(std::string("Hits: ") + names[mode]);
    syncMenu();
}

// Note what layer 2 of a hit map says about each art tile.
void Manager::readHits(const MapDataLayer& tiles, const MapDataLayer& hit) {
    m_Hits.marks.assign(m_ImageTileCount, {});
    for (size_t i = 0; i < tiles.data().size(); ++i) {
        const int art = tiles.data()[i];
        const int mark = hit.data()[i];
        if (art < 0 || art >= m_ImageTileCount || art == 1 || mark == 1 || m_Hits.marks[art].tile != 1) continue;

        SDL_Color colour = { 255, 0, 255, 128 };    // magenta: not a generated tile
        int shade = 128;
        for (const NamedSet& set : m_NamedSets) {
            const int step = mark - set.firstId;
            if (step < 0 || step >= set.count) continue;
            colour = set.colour;
            // spread the set's whole range evenly from AlphaMin to AlphaMax
            const HitViewConfig& view = m_Config.hitView();
            const float t = set.count > 1 ? step / float(set.count - 1) : 1.0f;
            shade = std::clamp((int)std::lround(view.alphaMin + (view.alphaMax - view.alphaMin) * t), 0, 255);
        }
        colour.a = std::min<Uint8>(colour.a, 128);  // the art must stay visible
        m_Hits.marks[art] = { mark, colour, (Uint8)shade };
    }
}

void Manager::showAnimDialog() {
    if (m_FileDialogBusy.exchange(true)) return;
    static const SDL_DialogFileFilter filters[] = { { "Map Data Files", "map" }, { "All files", "*" } };
    SDL_ShowOpenFileDialog(fileDialogCallback, (void*)(intptr_t)3, m_Window, filters, 2, nullptr, false);
}

// Reads a hit map for its animation only: the map being edited is left alone.
void Manager::loadAnim(const std::string& path) {
    Map hitMap;
    int sx = 0, sy = 0;
    std::string error;
    if (!MapFile::load(path, hitMap, m_TileSet.get(), &sx, &sy, &error)) {
        showMessage("Load failed", error, true);
        return;
    }
    // Old hit maps may name their layers differently: fall back to the third.
    const MapDataLayer* tiles = hitMap.getLayer(0);
    const MapDataLayer* anim = hitMap.findLayer(m_Config.hitMap().animLayer);
    if (!anim) anim = hitMap.getLayer(2);
    if (!tiles || !anim || anim->getWidth() != tiles->getWidth() || anim->getHeight() != tiles->getHeight()) {
        showMessage("Load failed", "That map has no animation layer (the third layer of a hit map).", true);
        return;
    }

    const MapDataLayer* hit = hitMap.findLayer(m_Config.hitMap().hitLayer);
    if (!hit) hit = hitMap.getLayer(1);
    if (hit && hit->getWidth() == tiles->getWidth() && hit->getHeight() == tiles->getHeight()) {
        readHits(*tiles, *hit);
    }
    else {
        m_Hits.marks.clear();
        m_Hits.mode = HitOverlay::Off;
    }

    std::vector<std::pair<int, int>> cells;
    for (size_t i = 0; i < tiles->data().size(); ++i) {
        cells.emplace_back(tiles->data()[i], anim->data()[i]);
    }
    m_Player.load(cells, m_ImageTileCount, m_Config.anim().zeroId, hitMapFill("Anim:0"));
    m_Player.playing = m_Player.animatedCount() > 0;
    SDL_Log("Anim: %d animated tiles, zero is tile id %d", m_Player.animatedCount(), m_Player.zeroId());
    showStatus(std::to_string(m_Player.animatedCount()) + " animated tiles (zero = id " +
               std::to_string(m_Player.zeroId()) + ")");
    syncMenu();
}

// ---- layer locking ----

// How many layers Configuration.xml enables (at least 1, the first layer always exists).
int Manager::configuredLayerCount() const {
    int count = 0;
    for (int i = 0; i < Map::kMaxLayers; ++i) {
        if (m_Config.layer(i)) count++;
    }
    return std::max(count, 1);
}

// Gives a new or loaded layer the role and lock of the <Layer> line with the
// same name. Neither is stored in .map files.  Layers without a line stay
// normal and unlocked.
void Manager::applyLayerConfig(MapDataLayer& layer) {
  const LayerConfig* config = m_Config.findLayer(layer.name);
  // layer.role = config ? config->role : MapLayerRole::Normal;
  //   if (config && config->locked) {
  //       layer.locked = true;
  //  }
  if (config != nullptr) {
    layer.logical = config->logical;
    layer.locked = config->locked;
  }
}

bool Manager::isEditable(MapDataLayer* layer) {
    if (layer && !layer->locked) {
        return true;
    }
    if (layer) {
        showStatus("Layer '" + layer->name + "' is locked - press K to unlock it");
    }
    return false;
}

void Manager::setLayerLocked(bool locked) {
    MapDataLayer* layer = m_Map->current();
    if (!layer) return;
    if (locked && (m_Interaction == Interaction::Draw || m_Interaction == Interaction::Waypoint)) {
        cancelInteraction();            // stop a stroke that is in progress
    }
    layer->locked = locked;
    showStatus("Layer '" + layer->name + "' " + (locked ? "locked" : "unlocked"));
    syncMenu();
    updateTitle();
    updateCursor();
}

void Manager::showStatus(const std::string& message) {
    m_StatusMessage = message;
    m_StatusUntil = SDL_GetTicks() + 2500;
}

void Manager::resizeMap(int w, int h) {
    m_Undo.clear();
    m_Map->resizeAll(w, h);
    m_Map->currentLayer = 0;            // the old editor also went back to the first layer
    m_MapView->clampScroll();
    checkWaypointLayer();
    syncMenu();
    updateTitle();
}

// ---- waypoints ----

void Manager::recalcWaypointCounter() {
    int highest = -1;
    for (const auto& layer : m_Map->layers) {
      //  if (layer->role == MapLayerRole::Waypoints) {
       if (layer->name == "WayPoints  ") {
            highest = std::max(highest, Waypoints::highestId(*layer, m_Waypoints.baseValue));
        }
    }
    m_Waypoints.counter = highest >= 0 ? highest + 1 : m_Waypoints.baseValue;
    m_Waypoints.toMove = 0;
}

void Manager::waypointCommand(int which) {
    if (!mouseInMap() || !m_Waypoints.enabled() || m_Interaction == Interaction::Waypoint) {
        return;
    }
    const SDL_Point cell = m_MapView->screenToCell(m_MouseX, m_MouseY);
    MapDataLayer* layer = m_Map->current();
    //if (!layer || layer->role != MapLayerRole::Waypoints) {
    //    showStatus("Select the layer configured as Waypoints first");
    //    return;
    //}
    if (!layer || layer->name != "WayPoints  ") {
        showStatus("Select the Waypoints layer first");
        return;
    }


    if (!isEditable(layer)) {
        return;
    }
    UndoScope scope(m_Undo, layer);
    if (which == 0) {
        Waypoints::place(*layer, cell.x, cell.y, m_Waypoints);
        return;
    }
    const bool wasCarrying = m_Waypoints.toMove != 0;
    if (Waypoints::relocate(*layer, cell.x, cell.y, m_Waypoints) && !wasCarrying) {
        m_CarryLayer = layer->name;
        m_CarryFrom = cell;
    }
}

// ---- waypoint draw mode ----

void Manager::enterWaypointMode() {
  // MapDataLayer* layer = m_Map->findLayer(MapLayerRole::Waypoints);
  MapDataLayer* layer = m_Map->findLayer("WayPoints  ");

  if (!layer) {
    showStatus("No layer is configured as Waypoints (Configuration.xml)");
    return;
  }
  layer->visible = true;  // no point editing what can't be seen
  for (int i = 0; i < m_Map->layerCount(); ++i) {
    if (m_Map->getLayer(i) == layer) {
      selectLayer(i);
    }
  }
  m_CutMode = false;
  m_MapView->m_HasHighlight = false;
  if (m_DrawMode != eWAYPOINT) {
    m_ModeBeforeWaypoints = m_DrawMode;
  }
  setDrawMode(eWAYPOINT);
  syncMenu();
  updateTitle();
  updateCursor();
}

void Manager::toggleWaypointMode() {
 
  static int last = 0;

  if (m_DrawMode == eWAYPOINT) {
    leaveWaypointMode();
    m_Map->currentLayer = last;
    syncMenu();
    updateTitle();
  } else {
    last= m_Map->currentLayer;
    enterWaypointMode();
  }
}

void Manager::leaveWaypointMode() {
  if (m_DrawMode == eWAYPOINT) {
    setDrawMode(m_ModeBeforeWaypoints);
  }
}

void Manager::checkWaypointLayer() {
//    const MapDataLayer* layer = m_Map->current();
  //  if (!layer || layer->role != MapLayerRole::Waypoints || !layer->visible) {
  //      leaveWaypointMode();
  //  }
    const MapDataLayer* layer = m_Map->current();
    if (!layer || layer->name != "WayPoints  " || !layer->visible) {
        leaveWaypointMode();
    }
}

// A carried waypoint is off the map, so it must not be left behind when the mode ends.
void Manager::returnCarriedWaypoint() {
    MapDataLayer* layer = m_Map->findLayer(m_CarryLayer);
    if (m_Waypoints.toMove == 0 || !layer || !layer->inBounds(m_CarryFrom.x, m_CarryFrom.y) ||
        layer->get(m_CarryFrom.x, m_CarryFrom.y) >= m_Waypoints.baseValue) {
        return;
    }
    UndoScope scope(m_Undo, layer);
    Waypoints::relocate(*layer, m_CarryFrom.x, m_CarryFrom.y, m_Waypoints);    // refused if locked
}

// Press on a waypoint: wait to see whether it is a click or a drag.
// Anything else: 'E' if a waypoint is being carried, otherwise 'W'.
void Manager::beginWaypointPress(SDL_Point cell) {
    MapDataLayer* layer = m_Map->current();
    const bool carrying = m_Waypoints.toMove != 0;
    const int id = layer ? layer->get(cell.x, cell.y) : -1;
//    const bool onWaypoint = layer && layer->role == MapLayerRole::Waypoints &&
 //                           m_Waypoints.enabled() && id >= m_Waypoints.baseValue;

    const bool onWaypoint = layer && layer->name == "WayPoints  " &&
        m_Waypoints.enabled() && id >= m_Waypoints.baseValue;


    if (carrying || !onWaypoint) {
        waypointCommand(carrying ? 1 : 0);
        return;
    }
    if (!isEditable(layer)) {
        return;
    }
    m_Undo.beginStroke(layer);          // the whole drag is one undo step
    m_Interaction = Interaction::Waypoint;
    m_DragId = id;
    m_DragCell = cell;
    m_DragMoved = false;
}

// Moves the waypoint with the mouse.  It never lands on another waypoint or off the map.
void Manager::dragWaypoint(SDL_Point cell) {
    MapDataLayer* layer = m_Map->current();
    if (!layer || layer->get(m_DragCell.x, m_DragCell.y) != m_DragId) {
        return;                         // the map changed under us
    }
    if (cell.x != m_DragCell.x || cell.y != m_DragCell.y) {
        m_DragMoved = true;             // a drag, even if it can't go there
    }
    if (!layer->inBounds(cell.x, cell.y) || layer->get(cell.x, cell.y) >= m_Waypoints.baseValue) {
        return;
    }
    layer->set(m_DragCell.x, m_DragCell.y, 1);      // the transparent block, as 'E' leaves behind
    layer->set(cell.x, cell.y, m_DragId);
    m_DragCell = cell;
}

void Manager::endWaypointPress() {
    m_Undo.endStroke();
    m_Interaction = Interaction::None;
    MapDataLayer* layer = m_Map->current();
    if (!m_DragMoved && layer && layer->get(m_DragCell.x, m_DragCell.y) == m_DragId) {
        UndoScope scope(m_Undo, layer);             // a click: pick it up, like 'E'
        if (Waypoints::relocate(*layer, m_DragCell.x, m_DragCell.y, m_Waypoints)) {
            m_CarryLayer = layer->name;
            m_CarryFrom = m_DragCell;
        }
    }
}

//void Manager::fillPathCounter() {
//    MapDataLayer* source = m_Map->findLayer(MapLayerRole::Waypoints);
//    MapDataLayer* target = m_Map->findLayer(MapLayerRole::PathCounter);
//    if (!source || !target) {
//        showMessage("Path counter",
//            "Configure one layer as Waypoints and another as PathCounter in Configuration.xml.", true);
//        return;
//    }
//    if (!isEditable(target)) {
//        return;
//    }
//    UndoScope scope(m_Undo, target);
//    const int lapLength = Waypoints::fillPathCounter(*source, *target, m_Waypoints.baseValue);
//    if (lapLength > 0) {
//        const std::string message = "Path counter built, length " + std::to_string(lapLength);
//        showStatus(message);
//    }
//}

// ---------------------------------------------------------------------------------
// files
// ---------------------------------------------------------------------------------

void Manager::showOpenDialog() {
    if (m_FileDialogBusy.exchange(true)) return;
    static const SDL_DialogFileFilter filters[] = { { "Map Data Files", "map" }, { "All files", "*" } };
    SDL_ShowOpenFileDialog(fileDialogCallback, (void*)(intptr_t)1, m_Window, filters, 2,
                           m_CurrentFile.empty() ? nullptr : m_CurrentFile.c_str(), false);
}

void Manager::showSaveDialog() {
    if (m_FileDialogBusy.exchange(true)) return;
    static const SDL_DialogFileFilter filters[] = { { "Map Data Files", "map" } };
    SDL_ShowSaveFileDialog(fileDialogCallback, (void*)(intptr_t)2, m_Window, filters, 1,
                           m_CurrentFile.empty() ? nullptr : m_CurrentFile.c_str());
}

// onFileDialogResult: called from a onFileDialogResult(*e) handleEvent
void Manager::onFileDialogResult(const SDL_Event& e) {
    m_FileDialogBusy = false;
    char* path = (char*)e.user.data1;
    if (!path) {
        return;             // cancelled (or the dialog failed)
    }
    std::string file = path;
    SDL_free(path);

    if (e.user.code == 3) {
        loadAnim(file);
    }
    else if (e.user.code == 1) {
        loadFromFile(file);
    }
    else if (e.user.code == 2) {
        if (fileNameOnly(file).find('.') == std::string::npos) {
            file += ".map";
        }
        saveToFile(file);
    }
}

bool Manager::saveToFile(const std::string& path) {
    std::string error;
    if (!MapFile::save(path, *m_Map, m_MapView->m_Frame->scrollOffset.x, m_MapView->m_Frame->scrollOffset.y, &error)) {
        showMessage("Save failed", error, true);
        return false;
    }
    m_CurrentFile = path;
    m_Map->name = fileNameOnly(path);
    updateTitle();
    return true;
}

bool Manager::loadFromFile(const std::string& path) {
    Map loaded;
    int sx = 0, sy = 0;
    std::string error;
    if (!MapFile::load(path, loaded, m_TileSet.get(), &sx, &sy, &error)) {
        showMessage("Open failed", error, true);
        return false;
    }

    m_Undo.clear();
    *m_Map = std::move(loaded);
    m_Map->setListener(&m_Undo);
    m_Map->currentLayer = 0;
    for (auto& layer : m_Map->layers) {
        applyLayerConfig(*layer);   //lock comes from Configuration.xml, not the .map file
    }
    m_Map->name = fileNameOnly(path);
    m_CurrentFile = path;
    m_MapView->m_Frame->scrollOffset = { sx, sy };
    m_MapView->clampScroll();
    recalcWaypointCounter();
    checkWaypointLayer();
    syncMenu();
    updateTitle();
    return true;
}

// ---------------------------------------------------------------------------------
// small ui helpers
// ---------------------------------------------------------------------------------

void Manager::showMessage(const std::string& title, const std::string& text, bool warning) {
    SDL_Log("%s: %s", title.c_str(), text.c_str());
    SDL_ShowSimpleMessageBox(warning ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION,
                             title.c_str(), text.c_str(), m_Window);
}

void Manager::showAbout() {
    showMessage("About MapEdit",
        m_AppTitle + "\n\n"
        "Built using C++ / SDL3\n"
        "with the additional libs SDL3_image and SDL3_ttf\n\n"
        "2013 - Paul Overy  (ported to SDL3 - 2026)", false);
}

void Manager::syncMenu() {
    std::vector<std::string> names;
    for (const auto& layer : m_Map->layers) {
        names.push_back(layer->name + (layer->locked ? "  [locked]" : "") + (layer->visible ? "" : "  [hidden]"));
    }
    WinMenu::setLayers(names, m_Map->currentLayer);
    WinMenu::setDrawMode(drawModeCommand(m_DrawMode));
    WinMenu::setPatternChecked(m_BrushAsMask);
    WinMenu::setAnim(m_Player.playing, m_Player.fps);
    WinMenu::setHits(m_Hits.isLoaded(), m_Hits.mode);
}

// "Map Editor v2.00 / brush: 3x2 / layer:'First Layer' / map:128x128 -- file.map"
void Manager::updateTitle() {
    if (!m_Window) return;
    std::string title = m_AppTitle;
    const TileClipboard& brush = activeBrush();
    if (!brush.empty()) {
        title += " / brush: " + std::to_string(brush.width) + "x" + std::to_string(brush.height);
    }
    if (const MapDataLayer* layer = m_Map->current()) {
        title += " / layer:'" + layer->name + "'";
        if (!layer->visible) title += " (hidden)";
        if (layer->locked) title += " (locked)";
    }
    title += " / map:" + std::to_string(m_Map->getWidth()) + "x" + std::to_string(m_Map->getHeight());
    if (!m_Map->name.empty()) title += " -- " + m_Map->name;

    if (title != m_LastTitle) {
        SDL_SetWindowTitle(m_Window, title.c_str());
        m_LastTitle = title;
    }
}

void Manager::updateCursor() {
    SDL_Cursor* wanted = m_CursorDefault;
    const SDL_FRect split = splitterRect();
    const bool panReady = m_Interaction == Interaction::None && m_PanMods != 0 &&
                          m_MouseInWindow && mouseInMap() && panKeyDown();
    if (m_Interaction == Interaction::Pan || panReady) {
        wanted = m_CursorPan;
    }
    else if (m_Interaction == Interaction::Splitter ||
        (m_Interaction == Interaction::None && m_MouseInWindow && m_MouseX >= split.x && m_MouseX < split.x + split.w)) {
        wanted = m_CursorResize;
    }
    else if (mouseInMap()) {
        const bool filling = isFillMode() && !m_CutMode;
        wanted = filling ? m_CursorFloodFill : m_CursorCrossHair;
        if (m_DrawMode == eWAYPOINT && !m_CutMode) {
            wanted = m_CursorWaypoint;
        }
        if (!m_CutMode && m_Map->current() && m_Map->current()->locked) {
            wanted = m_CursorLocked;        // can't draw here
        }
    }
    if (wanted != m_CursorCurrent) {
        SDL_SetCursor(wanted);
        m_CursorCurrent = wanted;
    }
}

// ---------------------------------------------------------------------------------
// drawing
// ---------------------------------------------------------------------------------

void Manager::drawBackground(SDL_Texture* checker, const SDL_FRect& area) {
    const SDL_Rect clip = { (int)area.x, (int)area.y, (int)area.w, (int)area.h };
    SDL_SetRenderClipRect(m_Renderer, &clip);
    SDL_RenderTextureTiled(m_Renderer, checker, nullptr, 1.0f, &area);
    SDL_SetRenderClipRect(m_Renderer, nullptr);
}

void Manager::drawStatusBar() {
    const SDL_FRect& map = m_MapView->m_Frame->area;
    const SDL_FRect bar = { map.x, map.y + map.h - kStatusBarHeight, map.w, (float)kStatusBarHeight };
    SDL_SetRenderDrawColor(m_Renderer, 0, 0, 0, 170);
    SDL_RenderFillRect(m_Renderer, &bar);

    const MapDataLayer* layer = m_Map->current();
    std::string status = "Layer " + std::to_string(m_Map->currentLayer + 1) + ": " + layer->name;
    if (layer->locked) status += " [LOCKED]";
    if (!layer->visible) status += " [hidden]";
    if (mouseInMap()) {
        const SDL_Point cell = m_MapView->screenToCell(m_MouseX, m_MouseY);
        status += "  |  " + std::to_string(cell.x) + "," + std::to_string(cell.y);
        if (layer->inBounds(cell.x, cell.y)) {
            status += "  tile " + std::to_string(layer->get(cell.x, cell.y));
        }
    }
    const TileClipboard& brush = activeBrush();
    if (!brush.empty()) {
        status += "  |  brush " + std::string(m_ActiveBrush ? "R " : "L ") +
                  std::to_string(brush.width) + "x" + std::to_string(brush.height);
    }
    static const char* modeNames[] = { "Draw", "Fill", "Draw random", "Fill random", "Line (joined)", "Line (overlap)", "Waypoints" };
    status += "  |  " + std::string(modeNames[m_DrawMode]);
    if (m_BrushAsMask) status += " +pattern";
    if (m_Waypoints.toMove != 0) {
        status += "  |  carrying waypoint " + std::to_string(m_Waypoints.toMove - m_Waypoints.baseValue + 1);
    }
    status += "  |  zoom " + std::to_string((int)std::lround(m_MapView->getScale() * 100)) + "%";
    if (m_CutMode) status += "  |  PICK BRUSH: drag over the map";
    m_Text.draw(status, bar.x + 6, bar.y + 2);

    // short lived message (e.g. "layer is locked") sitting just above the status bar
    if (SDL_GetTicks() < m_StatusUntil && !m_StatusMessage.empty()) {
        const SDL_FRect note = { map.x, bar.y - kStatusBarHeight, map.w, (float)kStatusBarHeight };
        SDL_SetRenderDrawColor(m_Renderer, 60, 10, 10, 225);
        SDL_RenderFillRect(m_Renderer, &note);
        m_Text.draw(m_StatusMessage, note.x + 6, note.y + 2);
    }
}

void Manager::run() {
    m_Player.update(SDL_GetTicks());
    if (m_ShutDown || !m_Renderer) {
        return;
    }

    SDL_SetRenderDrawColor(m_Renderer, 128, 128, 128, 255);
    SDL_RenderClear(m_Renderer);

    drawBackground(m_CheckerMap, m_MapView->m_Frame->area);
    drawBackground(m_CheckerPicker, m_TilePickerView->m_Frame->area);

    m_MapView->render(m_Renderer, m_SmallText);

    // splitter between map and picker
    const SDL_FRect split = splitterRect();
    SDL_SetRenderDrawColor(m_Renderer, 188, 188, 188, 255);
    SDL_RenderFillRect(m_Renderer, &split);

    m_TilePickerView->render(m_Renderer);

    // preview of what a click would stamp
    const bool previewMode = !isFillMode() && m_DrawMode != eWAYPOINT && !m_Map->current()->locked;
    if (mouseInMap() && m_Interaction == Interaction::None && !m_CutMode && previewMode && !m_Dialog.isOpen()) {
        const SDL_Point cell = m_MapView->screenToCell(m_MouseX, m_MouseY);
        if (m_BrushAsMask) m_MapView->renderTileOverlay(m_Renderer, activeBrush().sample(cell.x, cell.y), cell.x, cell.y);
        else               m_MapView->renderBrush(m_Renderer, activeBrush(), cell.x, cell.y);
    }
    // the carried waypoint follows the mouse
    if (m_DrawMode == eWAYPOINT && m_Waypoints.toMove != 0 && mouseInMap() && !m_Dialog.isOpen()) {
        const SDL_Point cell = m_MapView->screenToCell(m_MouseX, m_MouseY);
        m_MapView->renderCarriedWaypoint(m_Renderer, m_SmallText,
                                         m_Waypoints.toMove - m_Waypoints.baseValue, cell.x, cell.y);
    }
    if (m_Interaction == Interaction::Line) {
        const TileClipboard& brush = m_Brush[m_InteractionSide];
        for (const SDL_Point& p : lineStampPositions(m_LineStart, m_LineEnd, brush)) {
            if (m_BrushAsMask) m_MapView->renderTileOverlay(m_Renderer, brush.sample(p.x, p.y), p.x, p.y);
            else               m_MapView->renderBrush(m_Renderer, brush, p.x, p.y);
        }
    }

    drawStatusBar();
    m_Dialog.render(m_Renderer, m_Text, m_AppWidth, m_AppHeight);

    SDL_RenderPresent(m_Renderer);
    m_Help.render();
    if (!m_VSync) {
        SDL_Delay(8);
    }
}
