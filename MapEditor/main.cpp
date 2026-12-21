#define SDL_MAIN_USE_CALLBACKS 1  /* replaces main() */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "Manager.h"

#define TITLE "Map Editor v26.12.21 (SDL3)"

SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[]) {

    (void)appstate;
    SDL_Log("SDL_AppInit");

    Manager& man = Singleton<Manager>::GetInstanceByRef();
    if (!man.init(TITLE, 1280, 720)) {
        SDL_Log("SDL_APP_FAILURE");
        man.shutdown();
        return SDL_APP_FAILURE;
    }
   
    if (argc > 1) {
        man.loadFromFile(argv[1]);   // optional: MapEditor.exe mymap.map
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void* appstate) {
    (void)appstate;
    Manager& man = Singleton<Manager>::GetInstanceByRef();

    if (man.m_ShutDown) {
        return SDL_APP_SUCCESS;
    }
    man.run();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event) {
    (void)appstate;
    Manager& man = Singleton<Manager>::GetInstanceByRef();
    return man.handleEvent(event);
}

void SDL_AppQuit(void* appstate, SDL_AppResult result) {
    (void)appstate; (void)result;
    Manager& man = Singleton<Manager>::GetInstanceByRef();
    man.shutdown();
}
