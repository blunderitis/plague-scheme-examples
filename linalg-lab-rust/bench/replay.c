// Linux benchmark driver for the two unmodified interactive event loops.
#define _GNU_SOURCE
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <dlfcn.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { warmup = 24, samples = 120 };
static const int pins[][2] = {{205, 321}, {104, 122}, {285, 302}, {304, 326}};
static const char *names[] = {"bridge", "poster", "island", "track"};
static int page, step = -3, pending = -1;
static uint64_t input_time, draw_time;

static uint64_t nanos(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
static void *original(const char *name) {
    void *symbol = dlsym(RTLD_NEXT, name);
    if (!symbol) {
        fprintf(stderr, "missing profiling symbol %s\n", name);
        exit(2);
    }
    return symbol;
}
void glClear(GLbitfield mask) {
    static void (*next)(GLbitfield);
    if (!next)
        next = original("glClear");
    if (pending >= 0)
        draw_time = nanos();
    next(mask);
}
bool SDL_WaitEvent(SDL_Event *event) {
    static bool (*next)(SDL_Event *);
    if (!next)
        next = original("SDL_WaitEvent");
    bool ok = next(event);
    if (ok && event && pending >= 0 && event->type == SDL_EVENT_MOUSE_MOTION)
        input_time = nanos();
    return ok;
}
static void capture(void) {
    // Read outside the timed interval, before buffer swap.
    size_t size = 880 * 540 * 3;
    unsigned char *pixels = malloc(size);
    if (!pixels)
        exit(2);
    glReadPixels(0, 0, 880, 540, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    char path[80];
    snprintf(path, sizeof(path), "%s-%d.rgb", names[page], pending);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(pixels, 1, size, f) != size || fclose(f))
        exit(2);
    free(pixels);
}
static void push_key(SDL_Event *e, SDL_Scancode code) {
    e->type = SDL_EVENT_KEY_DOWN;
    e->key.scancode = code;
    e->key.key = SDL_GetKeyFromScancode(code, 0, false);
}
static void inject(void) {
    SDL_Event e = {0};
    pending = -1;
    if (page == 4) {
        push_key(&e, SDL_SCANCODE_ESCAPE);
    } else if (step == -3) {
        push_key(&e, SDL_SCANCODE_F1 + page);
        step = page == 3 ? -2 : -1;
    } else if (step == -2) {
        push_key(&e, SDL_SCANCODE_SPACE); // Pause the car for deterministic input.
        step++;
    } else if (step == -1) {
        e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = pins[page][0];
        e.button.y = 539 - pins[page][1];
        step++;
    } else if (step < warmup + samples) {
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.state = SDL_BUTTON_LMASK;
        e.motion.x = pins[page][0] + (step * 3 % 39) - 19;
        e.motion.y = 539 - (pins[page][1] + (step * 7 % 33) - 16);
        pending = step++;
        input_time = draw_time = 0;
    } else {
        e.type = SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.button = SDL_BUTTON_LEFT;
        ++page;
        step = -3;
    }
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    if (!SDL_PushEvent(&e)) {
        fprintf(stderr, "%s\n", SDL_GetError());
        exit(2);
    }
}
bool SDL_GL_SwapWindow(SDL_Window *w) {
    static bool (*next)(SDL_Window *);
    if (!next) {
        next = original("SDL_GL_SwapWindow");
        int width, height;
        if (!SDL_GetWindowSizeInPixels(w, &width, &height) || width != 880 || height != 540) {
            fputs("benchmark requires an 880x540 framebuffer\n", stderr);
            exit(2);
        }
        SDL_GL_SetSwapInterval(0);
        fprintf(stderr, "renderer: %s\n", (const char *)glGetString(GL_RENDERER));
    }
    glFinish();
    uint64_t end = nanos();
    if (pending >= warmup) {
        if (!input_time || draw_time <= input_time) {
            fputs("missing event/draw boundary\n", stderr);
            exit(2);
        }
        printf("%s,%d,%" PRIu64 ",%" PRIu64 "\n", names[page], pending - warmup, draw_time - input_time,
               end - input_time);
    }
    if (pending == warmup || pending == warmup + samples - 1)
        capture();
    bool ok = next(w);
    inject();
    return ok;
}
