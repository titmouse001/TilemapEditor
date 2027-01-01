#pragma once

#include "AnimPlayer.h"
#include "HitOverlay.h"

#include <atomic>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <SDL3_image/SDL_image.h>

#include "Singleton.h"
#include "Commands.h"
#include "Config.h"
#include "HelpWindow.h"
#include "InputDialog.h"
#include "Map.h"
#include "MapView.h"
#include "TextRenderer.h"
#include "TileClipboard.h"
#include "TileSet.h"
#include "TileSetView.h"
#include "Undo.h"
#include "Waypoints.h"

class Manager : private SingletonClient {
public:

    enum DrawMode { eDRAW, eFLOOD_FILL, eDRAW_SHUFFLE, eFLOOD_FILL_SHUFFLE, eLINE_JOINED, eLINE_SOLID, eWAYPOINT };

    // ---- life cycle (called from main.cpp) ----
    bool init(const char* title, int width, int height);
    void run();                                   // one frame
    void shutdown();
    SDL_AppResult handleEvent(SDL_Event* event);

    SDL_Window* getWindow() { return m_Window; }
    bool m_ShutDown = false;

    // Set before init() to use a different configuration file.
    void setConfigPath(const std::string& path) { m_ConfigPath = path; }

    // ---- actions ----
    void executeCommand(int command);
    bool saveToFile(const std::string& path);
    bool loadFromFile(const std::string& path);
    void createNewMap(int w, int h, bool addConfiguredLayers = false);
    void createHitMap();
    void setAnimRate(int fps);
    void showAnimDialog();
    void loadAnim(const std::string& path);
    AnimPlayer m_Player;
    HitOverlay m_Hits;
    void setHitMode(HitOverlay::Mode mode);
    void readHits(const MapDataLayer& tiles, const MapDataLayer& hit);
    int hitMapFill(const std::string& fill) const;

    struct NamedSet { std::string name; int firstId; int from; int count; SDL_Color colour; };
    std::vector<NamedSet> m_NamedSets;        // generated sets that have a Name
    int m_ImageTileCount = 0;                 // tiles cut from the tile image
    void resizeMap(int w, int h);

    // ---- access (used by the main loop's helpers and by tests) ----
    Map* getMap() { return m_Map.get(); }
    MapView* getMapView() { return m_MapView.get(); }
    TilesetView* getTilePickerView() { return m_TilePickerView.get(); }
    TileClipboard& getBrush(int side) { return m_Brush[side]; }
    UndoManager& getUndo() { return m_Undo; }
    WaypointState& getWaypoints() { return m_Waypoints; }
    DrawMode getDrawMode() const { return m_DrawMode; }
    bool getBrushAsMask() const { return m_BrushAsMask; }
    float getZoom() const { return m_MapView->getScale(); }
    SDL_Renderer* getRenderer() { return m_Renderer; }
    HelpWindow& getHelpWindow() { return m_Help; }
    Uint32 m_CommandEvent = 0;                    // custom SDL event types
    Uint32 m_FileEvent = 0;
    Uint32 m_MenuEvent = 0;                       // user.code 1 = a menu opened, 0 = it closed
    std::atomic<bool> m_FileDialogBusy{ false };

private:

    enum class Interaction { None, Splitter, Picker, Cut, Draw, Line, Pan, Waypoint };

    // setup helpers
    std::string resolvePath(const std::string& name) const;
    bool createCheckerTextures();
    SDL_Texture* createChecker(int pattern);
    void createCursors();
    void layout();

    // events
    void onKeyDown(const SDL_Event& e);
    void onMouseDown(const SDL_Event& e);
    void onMouseMotion(const SDL_Event& e);
    void onMouseUp(const SDL_Event& e);
    void onMouseWheel(const SDL_Event& e);
    void onFileDialogResult(const SDL_Event& e);
    void onDialogOk();

    // editing
    void applyBrushAt(int cellX, int cellY);
    void stampAt(int cellX, int cellY, bool randomise);
    std::vector<SDL_Point> lineStampPositions(SDL_Point from, SDL_Point to, const TileClipboard& brush) const;
    void commitLine();
    bool isLineMode() const { return m_DrawMode == eLINE_JOINED || m_DrawMode == eLINE_SOLID; }
    bool isFillMode() const { return m_DrawMode == eFLOOD_FILL || m_DrawMode == eFLOOD_FILL_SHUFFLE; }
    void cancelInteraction();
    void zoom(int direction);                     // +1 in, -1 out, 0 back to the configured default
    void toggleBrushAsMask();

    // layer locking
    bool isEditable(MapDataLayer* layer);          // false (plus a status message) when the layer is locked
    void setLayerLocked(bool locked);
    void applyLayerConfig(MapDataLayer& layer);    // role and lock from its <Layer> line
    int configuredLayerCount() const;
    void showStatus(const std::string& message);
    void finishCut();
    void updateCutHighlight(SDL_Point cell);
    void scrollHoveredView(int dx, int dy);
    void selectLayer(int index);
    void setDrawMode(DrawMode mode);
    void recalcWaypointCounter();
    void waypointCommand(int which);              // 0 place, 1 relocate
   // void fillPathCounter();
    void toggleWaypointMode();
    void enterWaypointMode();                     // also selects the Waypoints layer
    void leaveWaypointMode();                     // back to the mode used before (no-op otherwise)
    void checkWaypointLayer();                    // leave if the Waypoints layer isn't what we're on
    void returnCarriedWaypoint();                 // put a picked up waypoint back where it was
    void beginWaypointPress(SDL_Point cell);
    void dragWaypoint(SDL_Point cell);
    void endWaypointPress();
    void addLayer();
    void removeLayer();
    void clearCurrentLayer();
    void clearWholeMap();
    void fillEdge();
    void undo();

    // ui
    void showMessage(const std::string& title, const std::string& text, bool warning);
    void showAbout();
    void showOpenDialog();
    void showSaveDialog();
    void setPickerColumnsFromMouse(float mouseX);
    void syncMenu();
    void updateTitle();
    void updateCursor();
    void setupPan();
    bool panKeyDown() const { return m_PanMods == 0 || (SDL_GetModState() & m_PanMods) != 0; }
    TileClipboard& activeBrush() { return m_Brush[m_ActiveBrush]; }
    SDL_FRect splitterRect() const;
    bool mouseInMap() const;
    bool mouseInPicker() const;

    // rendering
    void drawBackground(SDL_Texture* checker, const SDL_FRect& area);
    void drawStatusBar();

    // ---- state ----
    std::string m_AppTitle;
    std::string m_ConfigPath = "Configuration.xml";
    Config m_Config;

    SDL_Window* m_Window = nullptr;
    SDL_Renderer* m_Renderer = nullptr;
    bool m_VSync = false;
    int m_AppWidth = 0, m_AppHeight = 0;

    SDL_Cursor* m_CursorDefault = nullptr;
    SDL_Cursor* m_CursorCrossHair = nullptr;
    SDL_Cursor* m_CursorFloodFill = nullptr;
    SDL_Cursor* m_CursorResize = nullptr;
    SDL_Cursor* m_CursorLocked = nullptr;
    SDL_Cursor* m_CursorWaypoint = nullptr; // circle with a dot in the middle
    SDL_Cursor* m_CursorCurrent = nullptr;

    SDL_Texture* m_CheckerMap = nullptr;
    SDL_Texture* m_CheckerPicker = nullptr;

    HelpWindow m_Help;              // the second window with the help text
    std::string m_FontPath;
    float m_UIFontSize = 16.0f;

    TextRenderer m_Text;            // UI text
    TextRenderer m_SmallText;       // numbers drawn on the map

    std::unique_ptr<TileSet> m_TileSet;
    std::unique_ptr<Map> m_Map;
    std::unique_ptr<MapView> m_MapView;
    std::unique_ptr<TilesetView> m_TilePickerView;

    TileClipboard m_Brush[2];       // 0 = left mouse button, 1 = right
    int m_ActiveBrush = 0;          // the brush last used/picked (shown as the preview)
    DrawMode m_DrawMode = eDRAW;
    bool m_CutMode = false;
    bool m_BrushAsMask = false;     // draw / line paint single cells sampled from the brush, repeating

    SDL_Keymod m_PanMods = SDL_KMOD_CTRL;  // 0 = no key needed
    Uint8 m_PanButton = SDL_BUTTON_RIGHT;
    SDL_FPoint m_PanFrom = { 0, 0 };        // mouse position when the drag began
    SDL_Point m_PanScroll = { 0, 0 };       // and the scroll position then
    SDL_Cursor* m_CursorPan = nullptr;

    UndoManager m_Undo;
    WaypointState m_Waypoints;
    DrawMode m_ModeBeforeWaypoints = eDRAW;
    std::string m_CarryLayer;               // where the carried waypoint came from
    SDL_Point m_CarryFrom = { 0, 0 };
    int m_DragId = 0;                       // waypoint under the pressed button
    SDL_Point m_DragCell = { 0, 0 };        // where it is now
    bool m_DragMoved = false;               // false on release = a click, so pick it up
    std::mt19937 m_Rng{ std::random_device{}() };

    int m_PickerColumns = 20;
    float m_PickerScale = 2.0f;
    float m_MapScale = 1.0f;
    float m_DefaultMapScale = 1.0f;   // what 'Reset Zoom' goes back to
    int m_WheelTiles = 1;

    // mouse
    float m_MouseX = 0, m_MouseY = 0;
    bool m_MouseInWindow = false;
    Interaction m_Interaction = Interaction::None;
    Uint8 m_InteractionButton = 0;
    int m_InteractionSide = 0;
    SDL_Point m_LastCell = { 0, 0 };
    SDL_Point m_CutStart = { 0, 0 };
    SDL_Point m_LineStart = { 0, 0 };
    SDL_Point m_LineEnd = { 0, 0 };

    // A menu is open, or one has only just closed: mouse presses in that time belong to the menu.
    bool m_MenuActive = false;
    Uint64 m_IgnoreMouseDownUntil = 0;

    // dialogs
    enum class DialogPurpose { None, NewMap, ResizeMap };
    InputDialog m_Dialog;
    DialogPurpose m_DialogPurpose = DialogPurpose::None;

    bool m_NewMapAddLayers = false;         // remembered tick of the New Map dialog
    std::string m_StatusMessage;            // short lived message shown over the status bar
    Uint64 m_StatusUntil = 0;

    std::string m_CurrentFile;
    std::string m_LastTitle;

private:
    friend class Singleton<Manager>;
    Manager() = default;
    ~Manager() = default;
};
