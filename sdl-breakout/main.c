#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "embed/eval.h"
#include <stdio.h>
#include <string.h>

enum { SPRITES = 5, CLIPS = 4, MUSIC = 3 };
static const char *images[SPRITES] = {"bg.png", "block.png", "paddle.png", "ball.png", "dialogue_box.png"};
static const char *sounds[CLIPS] = {"ball_collision.wav", "ball_collision_paddle.wav", "ball_fall.wav", "song.wav"};

typedef struct {
    Uint8 *samples;
    Uint32 length;
    SDL_AudioStream *stream;
} Clip;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *textures[SPRITES];
    SDL_AudioDeviceID device;
    Clip clips[CLIPS];
    pscm_vm *vm;
    pscm_handle *tick, *draw;
} Game;

static char *resource(const char *folder, const char *name) {
    char *path = NULL;
    const char *base = SDL_GetBasePath();
    if (!base || SDL_asprintf(&path, "%s%s%s", base, folder, name) < 0) return NULL;
    return path;
}

static bool load_assets(Game *g) {
    for (int i = 0; i < SPRITES; i++) {
        char *path = resource("assets/", images[i]);
        SDL_Surface *surface = path ? SDL_LoadPNG(path) : NULL;
        SDL_free(path);
        if (!surface) return false;
        g->textures[i] = SDL_CreateTextureFromSurface(g->renderer, surface);
        SDL_DestroySurface(surface);
        if (!g->textures[i] || !SDL_SetTextureScaleMode(g->textures[i], SDL_SCALEMODE_NEAREST)) return false;
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        g->device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (!g->device) {
        SDL_Log("Continuing silently: %s", SDL_GetError());
        return true;
    }
    for (int i = 0; i < CLIPS; i++) {
        char *path = resource("assets/", sounds[i]);
        Clip *clip = &g->clips[i];
        SDL_AudioSpec format;
        bool ok = path && SDL_LoadWAV(path, &format, &clip->samples, &clip->length);
        SDL_free(path);
        if (!ok) return false;
        clip->stream = SDL_CreateAudioStream(&format, NULL);
        if (!clip->stream || !SDL_BindAudioStream(g->device, clip->stream)) return false;
    }
    return SDL_SetAudioStreamGain(g->clips[MUSIC].stream, 0.4f);
}

static int integer(scm_val value) {
    if (!scm_is_fixnum(value) || scm_to_fixnum(value) < -32768 || scm_to_fixnum(value) > 32767)
        pscm_fail("expected a small integer");
    return (int)scm_to_fixnum(value);
}

static scm_val sprite(void *ctx, size_t argc, const scm_val *v) {
    (void)argc;
    Game *g = ctx;
    int index = integer(v[0]);
    if (index < 0 || index >= SPRITES) pscm_fail("invalid sprite");
    SDL_FRect dst = {(float)integer(v[1]), (float)integer(v[2]), 0, 0};
    SDL_Texture *t = g->textures[index];
    if (!SDL_GetTextureSize(t, &dst.w, &dst.h) || !SDL_RenderTexture(g->renderer, t, NULL, &dst))
        pscm_fail(SDL_GetError());
    return SCM_VOID;
}

static scm_val shade(void *ctx, size_t argc, const scm_val *v) {
    (void)argc; (void)v;
    SDL_Renderer *r = ((Game *)ctx)->renderer;
    if (!SDL_SetRenderDrawColor(r, 77, 170, 182, 180) || !SDL_RenderFillRect(r, NULL))
        pscm_fail(SDL_GetError());
    return SCM_VOID;
}

static scm_val label(void *ctx, size_t argc, const scm_val *v) {
    (void)argc;
    SDL_Renderer *r = ((Game *)ctx)->renderer;
    if (!scm_is_string(v[2])) pscm_fail("label! requires a string");
    scm_string_t *s = scm_to_ptr(v[2]);
    if (!SDL_SetRenderDrawColor(r, 34, 32, 32, 255) ||
        !SDL_RenderDebugText(r, (float)integer(v[0]), (float)integer(v[1]), s->data))
        pscm_fail(SDL_GetError());
    return SCM_VOID;
}

static scm_val sound(void *ctx, size_t argc, const scm_val *v) {
    (void)argc;
    Game *g = ctx;
    int i = integer(v[0]);
    if (i < 0 || i >= MUSIC) pscm_fail("invalid sound");
    Clip *clip = &g->clips[i];
    if (g->device && (!SDL_ClearAudioStream(clip->stream) ||
                      !SDL_PutAudioStreamData(clip->stream, clip->samples, (int)clip->length)))
        pscm_fail(SDL_GetError());
    return SCM_VOID;
}

static bool script(Game *g, const char *name, pscm_error *error) {
    char *path = resource("", name);
    size_t size;
    char *source = path ? SDL_LoadFile(path, &size) : NULL;
    if (!source) SDL_Log("Loading %s: %s", name, SDL_GetError());
    bool ok = source && !memchr(source, 0, size) && pscm_eval(g->vm, path, source, NULL, error) == PSCM_OK;
    SDL_free(source);
    SDL_free(path);
    return ok;
}

static pscm_handle *procedure(Game *g, const char *name, pscm_error *error) {
    scm_val proc;
    if (!pscm_lookup(g->vm, name, &proc, error)) return NULL;
    pscm_handle *handle = pscm_retain(g->vm, proc);
    if (!handle) SDL_Log("Could not retain %s", name);
    return handle;
}

static bool start(Game *g, pscm_error *e) {
    g->vm = pscm_vm_create(stdout, e);
    if (!g->vm) return false;
    pscm_vm_set_budget(g->vm, 150000);
    return pscm_vm_set_gc_interval(g->vm, 1024 * 1024) &&
           pscm_register(g->vm, "sprite!", 3, 3, sprite, g, e) &&
           pscm_register(g->vm, "shade!", 0, 0, shade, g, e) &&
           pscm_register(g->vm, "label!", 3, 3, label, g, e) &&
           pscm_register(g->vm, "sound!", 1, 1, sound, g, e) &&
           script(g, "game.scm", e) &&
           (g->tick = procedure(g, "tick", e)) && (g->draw = procedure(g, "draw", e));
}

static bool frame(Game *g, pscm_error *e) {
    if (!SDL_SetRenderDrawColor(g->renderer, 0, 0, 0, 255) || !SDL_RenderClear(g->renderer) ||
        !pscm_call(g->vm, pscm_value(g->draw), 0, NULL, NULL, e) || !SDL_RenderPresent(g->renderer))
        return false;
    Clip *music = &g->clips[MUSIC];
    if (g->device && SDL_GetAudioStreamQueued(music->stream) < 4096)
        return SDL_PutAudioStreamData(music->stream, music->samples, (int)music->length);
    return true;
}

static bool play(Game *g, pscm_error *e) {
    const Uint64 step = SDL_NS_PER_SECOND / 60;
    Uint64 previous = SDL_GetTicksNS(), lag = 0;
    bool launch = false, start_pressed = false;
    for (;;) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) return true;
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                if (event.key.key == SDLK_ESCAPE) return true;
                if (event.key.key == SDLK_Z) start_pressed = true;
                if (event.key.key == SDLK_UP) launch = true;
            }
        }
        Uint64 now = SDL_GetTicksNS();
        lag += SDL_min(now - previous, step * 6);
        previous = now;
        if (lag < step) { SDL_Delay(1); continue; }
        const bool *keys = SDL_GetKeyboardState(NULL);
        while (lag >= step) {
            scm_val args[] = {scm_from_fixnum(keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT]),
                              launch ? SCM_TRUE : SCM_FALSE, start_pressed ? SCM_TRUE : SCM_FALSE};
            if (!pscm_call(g->vm, pscm_value(g->tick), 3, args, NULL, e)) return false;
            lag -= step;
            launch = start_pressed = false;
        }
        if (!frame(g, e)) return false;
    }
}

int main(int argc, char **argv) {
    bool smoke = argc == 2 && !strcmp(argv[1], "--smoke-test");
    Game g = {0};
    pscm_error error = {0};
    bool ok = SDL_Init(SDL_INIT_VIDEO) &&
              SDL_CreateWindowAndRenderer("SDL Breakout", 768, 720, SDL_WINDOW_RESIZABLE, &g.window, &g.renderer) &&
              SDL_SetRenderLogicalPresentation(g.renderer, 256, 240, SDL_LOGICAL_PRESENTATION_LETTERBOX) &&
              SDL_SetRenderDrawBlendMode(g.renderer, SDL_BLENDMODE_BLEND) &&
              load_assets(&g) && start(&g, &error) && frame(&g, &error);
    if (ok && smoke) {
        ok = script(&g, "smoke.scm", &error) && pscm_vm_collect(g.vm) && frame(&g, &error);
    } else if (ok) {
        ok = play(&g, &error);
    }
    if (!ok) fprintf(stderr, "Breakout: %s\n", error.message[0] ? error.message : SDL_GetError());
    pscm_release(g.draw);
    pscm_release(g.tick);
    pscm_vm_destroy(g.vm);
    for (int i = 0; i < CLIPS; i++) {
        SDL_DestroyAudioStream(g.clips[i].stream);
        SDL_free(g.clips[i].samples);
    }
    if (g.device) SDL_CloseAudioDevice(g.device);
    for (int i = 0; i < SPRITES; i++) SDL_DestroyTexture(g.textures[i]);
    SDL_DestroyRenderer(g.renderer);
    SDL_DestroyWindow(g.window);
    SDL_Quit();
    return ok ? 0 : 1;
}
