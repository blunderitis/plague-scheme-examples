#pragma once
#include "embed/eval.h"
#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Zero-initialize before registration. Destroy GL clients before closing. */
typedef struct {
    SDL_Window *window;
    SDL_GLContext context;
    bool video;
} plague_sdl3;

int plague_sdl3_register(pscm_vm *vm, plague_sdl3 *host, pscm_error *error);
void plague_sdl3_close(plague_sdl3 *host);

#ifdef __cplusplus
}
#endif
