#include "sdl3.h"
#include <limits.h>
#include <string.h>

void plague_sdl3_close(plague_sdl3 *host) {
    if (host->context) SDL_GL_DestroyContext(host->context);
    if (host->window) SDL_DestroyWindow(host->window);
    if (host->video) SDL_QuitSubSystem(SDL_INIT_VIDEO);
    *host = (plague_sdl3){0};
}

static int dimension(scm_val value) {
    if (!scm_is_fixnum(value) || scm_to_fixnum(value) <= 0 || scm_to_fixnum(value) > INT_MAX)
        pscm_fail("sdl-open-gl!: expected a positive window dimension");
    return (int)scm_to_fixnum(value);
}

static scm_val open_window(void *context, size_t argc, const scm_val *args) {
    (void)argc;
    plague_sdl3 *host = context;
    if (host->window) pscm_fail("sdl-open-gl!: window already open");
    if (!scm_is_string(args[0])) pscm_fail("sdl-open-gl!: expected a window title");
    const scm_string_t *title = scm_to_ptr(args[0]);
    if (memchr(title->data, 0, title->length)) pscm_fail("sdl-open-gl!: title contains NUL");
    int width = dimension(args[1]), height = dimension(args[2]);
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) pscm_fail(SDL_GetError());
    host->video = true;
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE) &&
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3) &&
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3) &&
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1)) {
        host->window = SDL_CreateWindow(title->data, width, height,
                                       SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (host->window) host->context = SDL_GL_CreateContext(host->window);
    }
    if (!host->context) {
        char error[512];
        SDL_strlcpy(error, SDL_GetError(), sizeof(error));
        plague_sdl3_close(host);
        pscm_fail(error);
    }
    return SCM_VOID;
}

static scm_val wait_event(void *context, size_t argc, const scm_val *args) {
    (void)argc;
    (void)args;
    plague_sdl3 *host = context;
    if (!host->window) pscm_fail("sdl-wait-event: open a window first");
    SDL_Event event;
    while (SDL_WaitEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            return scm_intern("quit", 4);
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            return scm_intern("redraw", 6);
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (event.button.button == SDL_BUTTON_LEFT) {
                scm_val x = scm_make_flonum(event.button.x);
                scm_val y = scm_make_flonum(event.button.y);
                return scm_cons(scm_intern("pointer-down", 12), scm_cons(x, scm_cons(y, SCM_NIL)));
            }
            break;
        case SDL_EVENT_TEXT_INPUT:
            return scm_cons(scm_intern("text", 4), scm_make_string(event.text.text, strlen(event.text.text)));
        case SDL_EVENT_KEY_DOWN: {
            const char *key = SDL_GetScancodeName(event.key.scancode);
            return scm_make_string(key, strlen(key));
        }
        }
    }
    pscm_fail(SDL_GetError());
    return SCM_VOID;
}

static scm_val text_input(void *context, size_t argc, const scm_val *args) {
    (void)argc;
    plague_sdl3 *host = context;
    if (!host->window) pscm_fail("sdl-text-input!: open a window first");
    if (args[0] != SCM_TRUE && args[0] != SCM_FALSE) pscm_fail("sdl-text-input!: expected a boolean");
    if (!(args[0] == SCM_TRUE ? SDL_StartTextInput(host->window) : SDL_StopTextInput(host->window)))
        pscm_fail(SDL_GetError());
    return SCM_VOID;
}

static scm_val swap_window(void *context, size_t argc, const scm_val *args) {
    (void)argc;
    (void)args;
    plague_sdl3 *host = context;
    if (!host->window) pscm_fail("sdl-swap!: open a window first");
    if (!SDL_GL_SwapWindow(host->window)) pscm_fail(SDL_GetError());
    return SCM_VOID;
}

int plague_sdl3_register(pscm_vm *vm, plague_sdl3 *host, pscm_error *error) {
    return pscm_register(vm, "sdl-open-gl!", 3, 3, open_window, host, error) &&
           pscm_register(vm, "sdl-wait-event", 0, 0, wait_event, host, error) &&
           pscm_register(vm, "sdl-text-input!", 1, 1, text_input, host, error) &&
           pscm_register(vm, "sdl-swap!", 0, 0, swap_window, host, error);
}
