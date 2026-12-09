#include "embed/eval.h"
#include "font.h"
#include "physics.h"
#include "runtime/prims.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *images[] = {"environment_bg",
                               "environment_wall",
                               "environment_rockySurface",
                               "newPlayer_newPlayer",
                               "enemies_flyerBody",
                               "enemies_spikeBody",
                               "enemies_starfish",
                               "enemies_bossBody",
                               "enemies_egg",
                               "environment_vine",
                               "environment_crack",
                               "items_blaster",
                               "items_rocketLauncher",
                               "items_spearGun",
                               "items_aquaPack",
                               "items_healthPickup",
                               "enemies_flyerEye",
                               "enemies_bigBossEye",
                               "newPlayer2_armBlaster",
                               "newPlayer2_armRocket",
                               "newPlayer2_armSpearLoaded",
                               "newPlayer2_body",
                               "newPlayer2_helmet",
                               "newPlayer_jetpack",
                               "newPlayer_aquapack",
                               "newPlayer2_arm",
                               "enemies_flyerWing1",
                               "enemies_flyerWing2",
                               "enemies_spikeProj",
                               "player_bomb",
                               "newPlayer_spear",
                               "enemies_evilBubble",
                               "tile",
                               "surface_down",
                               "surface_right",
                               "surface_left",
                               "title",
                               "new_game",
                               "continue",
                               "sound",
                               "github",
                               "newPlayer2_backArm",
                               "newPlayer2_armSpear",
                               "items_pickup_back",
                               "environment_waterSheet",
                               "fire_fire_1",
                               "fire_fire_2",
                               "fire_fire_3",
                               "fire_fire_4",
                               "fire_fire_5",
                               "environment_breakParticle"};
static const char *audio[] = {
    "laser2",      "bombShot", "spear",  "playerHurt", "itemGet",   "enemyHurt",
    "explosion",   "menu",     "cavern", "danger",     "boss",      "ending",
    "intro",       "text",     "click",  "helloBoss",  "bossLaser", "bossDie",
    "bossExplode", "starfish", "spikes", "splash"};
enum { FIRST_SONG = 7, LAST_SONG = 12, WIDTH = 576, HEIGHT = 384 };
typedef struct {
  SDL_AudioStream *stream;
  Uint8 *samples;
  Uint32 length;
} Clip;
typedef struct {
  FlightWorld *flight;
  Font *fonts[2];
  SDL_Window *window;
  SDL_Renderer *renderer;
  SDL_Texture *textures[SDL_arraysize(images)];
  SDL_AudioDeviceID device;
  Clip clips[SDL_arraysize(audio)];
  uint64_t random_state;
  int song;
  bool mute, smoke;
  char *save_path;
  pscm_vm *vm;
  pscm_handle *tick, *draw;
} Game;

static char *path(const char *name, const char *ext) {
  char *p = NULL;
  const char *base = SDL_GetBasePath();
  if (!base || SDL_asprintf(&p, "%sdata/%s%s", base, name, ext) < 0)
    return NULL;
  return p;
}
static float num(scm_val v) {
  if (scm_is_fixnum(v))
    return (float)scm_to_fixnum(v);
  if (scm_is_rational(v) || scm_is_extended(v))
    v = scm_exact_to_inexact(v);
  if (scm_is_flonum(v))
    return (float)((scm_flonum_t *)scm_to_ptr(v))->value;
  pscm_fail("expected screen coordinate");
  return 0;
}
static int index_of(scm_val v, int count) {
  if (!scm_is_fixnum(v) || scm_to_fixnum(v) < 0 || scm_to_fixnum(v) >= count)
    pscm_fail("bad asset index");
  return (int)scm_to_fixnum(v);
}
static scm_val image(void *context, size_t n, const scm_val *v) {
  (void)n;
  Game *g = context;
  int id = index_of(v[0], SDL_arraysize(images));
  SDL_Texture *t = g->textures[id];
  SDL_FRect dst = {num(v[1]), num(v[2]), num(v[3]), num(v[4])};
  if (dst.x + dst.w < 0 || dst.y + dst.h < 0 || dst.x >= WIDTH ||
      dst.y >= HEIGHT)
    return SCM_VOID;
  int style = index_of(v[5], 3);
  bool ok = style == 1
                ? SDL_RenderTextureTiled(g->renderer, t, NULL, 0.25f, &dst)
                : SDL_RenderTextureRotated(
                      g->renderer, t, NULL, &dst, num(v[6]), NULL,
                      style == 2 ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
  if (!ok)
    pscm_fail(SDL_GetError());
  return SCM_VOID;
}
// LÖVE-style origin in source pixels, including signed scale and an optional
// animation frame.
static scm_val sprite(void *ctx, size_t n, const scm_val *v) {
  Game *g = ctx;
  SDL_Texture *t = g->textures[index_of(v[0], SDL_arraysize(images))];
  float sx = num(v[4]), sy = num(v[5]);
  SDL_FRect src = {0, 0, (float)t->w, (float)t->h};
  if (n == 10) {
    src.w = src.h;
    src.x = src.w * num(v[9]);
  }
  float ox = num(v[6]), oy = num(v[7]);
  if (ox < 0)
    ox = src.w / 2;
  if (oy < 0)
    oy = src.h / 2;
  SDL_FPoint origin = {sx < 0 ? (src.w - ox) * -sx : ox * sx,
                       sy < 0 ? (src.h - oy) * -sy : oy * sy};
  SDL_FRect dst = {num(v[1]) - origin.x, num(v[2]) - origin.y,
                   src.w * fabsf(sx), src.h * fabsf(sy)};
  Uint32 rgba = (Uint32)scm_to_fixnum(v[8]);
  SDL_FlipMode flip = (SDL_FlipMode)((sx < 0 ? SDL_FLIP_HORIZONTAL : 0) |
                                     (sy < 0 ? SDL_FLIP_VERTICAL : 0));
  if (!SDL_SetTextureColorMod(t, rgba >> 24, (rgba >> 16) & 255,
                              (rgba >> 8) & 255) ||
      !SDL_SetTextureAlphaMod(t, rgba & 255) ||
      !SDL_RenderTextureRotated(g->renderer, t, &src, &dst,
                                num(v[3]) * 57.295779513, &origin, flip))
    pscm_fail(SDL_GetError());
  SDL_SetTextureColorMod(t, 255, 255, 255);
  SDL_SetTextureAlphaMod(t, 255);
  return SCM_VOID;
}
static void color(SDL_Renderer *r, scm_val v) {
  Uint32 rgba = (Uint32)scm_to_fixnum(v);
  SDL_SetRenderDrawColor(r, rgba >> 24, (rgba >> 16) & 255, (rgba >> 8) & 255,
                         rgba & 255);
}
static scm_val rect(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  SDL_Renderer *r = ((Game *)ctx)->renderer;
  SDL_FRect dst = {num(v[0]), num(v[1]), num(v[2]), num(v[3])};
  color(r, v[4]);
  if (!SDL_RenderFillRect(r, &dst))
    pscm_fail(SDL_GetError());
  return SCM_VOID;
}
static scm_val beam(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  SDL_Renderer *renderer = ((Game *)ctx)->renderer;
  float x = num(v[0]), y = num(v[1]), dx = num(v[2]), dy = num(v[3]);
  float length = hypotf(dx, dy);
  if (!length)
    return SCM_VOID;
  float mult = num(v[4]) / (2 * length);
  float nx = -dy * mult, ny = dx * mult;
  Uint32 rgba = (Uint32)scm_to_fixnum(v[5]);
  SDL_FColor c = {(rgba >> 24) / 255.f, ((rgba >> 16) & 255) / 255.f,
                  ((rgba >> 8) & 255) / 255.f, (rgba & 255) / 255.f};
  SDL_Vertex vertices[] = {{{x + nx, y + ny}, c, {0, 0}},
                           {{x - nx, y - ny}, c, {0, 0}},
                           {{x + dx + nx, y + dy + ny}, c, {0, 0}},
                           {{x + dx - nx, y + dy - ny}, c, {0, 0}}};
  int indices[] = {0, 1, 2, 2, 1, 3};
  if (!SDL_RenderGeometry(renderer, NULL, vertices, 4, indices, 6))
    pscm_fail(SDL_GetError());
  return SCM_VOID;
}
static scm_val disc(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  SDL_Renderer *renderer = ((Game *)ctx)->renderer;
  float x = num(v[0]), y = num(v[1]), r = num(v[2]);
  int sides = SDL_clamp((int)ceilf(r * 2), 8, 128);
  Uint32 rgba = (Uint32)scm_to_fixnum(v[3]);
  SDL_FColor tint = {(rgba >> 24) / 255.f, ((rgba >> 16) & 255) / 255.f,
                     ((rgba >> 8) & 255) / 255.f, (rgba & 255) / 255.f};
  SDL_Vertex vertices[129] = {{0}};
  int indices[384];
  vertices[0].position = (SDL_FPoint){x, y};
  vertices[0].color = tint;
  for (int i = 0; i < sides; i++) {
    float a = i * 6.283185307f / sides;
    vertices[i + 1].position = (SDL_FPoint){x + r * cosf(a), y + r * sinf(a)};
    vertices[i + 1].color = tint;
    indices[3 * i] = 0;
    indices[3 * i + 1] = i + 1;
    indices[3 * i + 2] = 1 + (i + 1) % sides;
  }
  if (!SDL_RenderGeometry(renderer, NULL, vertices, sides + 1, indices,
                          3 * sides))
    pscm_fail(SDL_GetError());
  return SCM_VOID;
}
static scm_val flight_reset(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  Game *g = ctx;
  flight_destroy(g->flight);
  g->flight = flight_create(num(v[0]), num(v[1]));
  return SCM_VOID;
}
static scm_val wall_add(void *ctx, size_t n, const scm_val *v) {
  return scm_from_fixnum(flight_wall(((Game *)ctx)->flight, num(v[0]),
                                     num(v[1]), num(v[2]), num(v[3]),
                                     n == 5 && v[4] != SCM_FALSE));
}
static scm_val pilot_contact(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  return flight_touches_pilot(((Game *)ctx)->flight, (int)num(v[0]))
             ? SCM_TRUE
             : SCM_FALSE;
}
static scm_val wall_change(void *ctx, size_t n, const scm_val *v) {
  FlightWorld *w = ((Game *)ctx)->flight;
  if (n == 1)
    flight_wall_remove(w, (int)num(v[0]));
  else if (n == 3)
    flight_wall_move(w, (int)num(v[0]), num(v[1]), num(v[2]));
  else
    pscm_fail("expected a wall handle or a handle and position");
  return SCM_VOID;
}
static scm_val clear_view(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  return flight_clear_view(((Game *)ctx)->flight, num(v[0]), num(v[1]),
                           num(v[2]), num(v[3]))
             ? SCM_TRUE
             : SCM_FALSE;
}
static scm_val motion_vector(float state[4]) {
  scm_val values = scm_make_vector(4, SCM_FALSE);
  for (int i = 0; i < 4; i++)
    scm_vector_set(values, scm_from_fixnum(i), scm_make_flonum(state[i]));
  return values;
}
static scm_val add_actor(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  return scm_from_fixnum(flight_actor(((Game *)ctx)->flight, num(v[0]),
                                      num(v[1]), num(v[2]), num(v[3]),
                                      v[4] != SCM_FALSE));
}
static scm_val actor_motion(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  float state[4];
  if (!flight_actor_state(((Game *)ctx)->flight, (int)num(v[0]), state))
    pscm_fail("unknown physics body");
  return motion_vector(state);
}
static scm_val add_projectile(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  return scm_from_fixnum(flight_projectile(
      ((Game *)ctx)->flight, num(v[0]), num(v[1]), num(v[2]), num(v[3]),
      num(v[4]), v[5] != SCM_FALSE, v[6] != SCM_FALSE));
}
static scm_val body_contact(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  return scm_from_fixnum(flight_contact(((Game *)ctx)->flight, (int)num(v[0])));
}
static scm_val actor_force(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  flight_force(((Game *)ctx)->flight, (int)num(v[0]), num(v[1]), num(v[2]),
               v[3] != SCM_FALSE);
  return SCM_VOID;
}
static scm_val advance_flight(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  float state[] = {num(v[0]), num(v[1]), num(v[2]), num(v[3])};
  flight_step(((Game *)ctx)->flight, state, num(v[4]), num(v[5]));
  return motion_vector(state);
}
static scm_val draw_text(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  Game *g = ctx;
  int font = index_of(v[0], 2);
  if (!scm_is_string(v[4]))
    pscm_fail("expected text");
  if (!font_draw(g->fonts[font], g->renderer,
                 ((scm_string_t *)scm_to_ptr(v[4]))->data, num(v[1]), num(v[2]),
                 num(v[3]), (Uint8)num(v[5]), num(v[6]),
                 n == 8 ? (Uint32)scm_to_fixnum(v[7]) : 0xffffff))
    pscm_fail(SDL_GetError());
  return SCM_VOID;
}
static scm_val stop_music(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  (void)v;
  Game *g = ctx;
  if (g->song >= 0)
    SDL_ClearAudioStream(g->clips[g->song].stream);
  g->song = -1;
  return SCM_VOID;
}
// The published WASM build uses musl rand/srand. Keep its stream local to this
// VM.
static scm_val game_random(void *ctx, size_t n, const scm_val *v) {
  Game *g = ctx;
  if (n) {
    g->random_state = (uint32_t)scm_to_fixnum(v[0]) - UINT32_C(1);
    return SCM_VOID;
  }
  g->random_state = g->random_state * UINT64_C(6364136223846793005) + 1;
  return scm_make_flonum((double)((g->random_state >> 33) % INT32_MAX) /
                         INT32_MAX);
}
static scm_val music_gain(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  Game *g = ctx;
  if (g->song >= 0 &&
      !SDL_SetAudioStreamGain(g->clips[g->song].stream, num(v[0])))
    pscm_fail(SDL_GetError());
  return SCM_VOID;
}
/* Samples are immutable and each stream is destroyed before freeing its clip. */
static bool queue_clip(Clip *clip) {
  return SDL_PutAudioStreamDataNoCopy(clip->stream, clip->samples,
                                      (int)clip->length, NULL, NULL);
}
static scm_val play_audio(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  Game *g = ctx;
  int i = index_of(v[0], SDL_arraysize(audio));
  if (!g->device)
    return SCM_VOID;
  if (i >= FIRST_SONG && i <= LAST_SONG) {
    if (g->song == i)
      return SCM_VOID;
    if (g->song >= 0)
      SDL_ClearAudioStream(g->clips[g->song].stream);
    g->song = i;
    SDL_SetAudioStreamGain(g->clips[i].stream, 1.0f);
  }
  Clip *c = &g->clips[i];
  if (!SDL_ClearAudioStream(c->stream) ||
      !queue_clip(c))
    pscm_fail(SDL_GetError());
  return SCM_VOID;
}
static scm_val menu_action(void *ctx, size_t n, const scm_val *v) {
  (void)n;
  Game *g = ctx;
  if (scm_to_fixnum(v[0]) == 1) {
    g->mute = !g->mute;
    if (g->device)
      SDL_SetAudioDeviceGain(g->device, g->mute ? 0.0f : 1.0f);
  } else if (!g->smoke) {
    SDL_OpenURL("https://github.com/challacade/cavern");
  }
  return g->mute ? SCM_TRUE : SCM_FALSE;
}
static scm_val checkpoint(void *ctx, size_t n, const scm_val *v) {
  Game *g = ctx;
  if (!g->save_path)
    return SCM_FALSE;
  if (!n) {
    size_t len;
    char *data = SDL_LoadFile(g->save_path, &len);
    if (!data)
      return SCM_FALSE;
    scm_val result = len <= 2048 ? scm_make_string(data, len) : SCM_FALSE;
    SDL_free(data);
    return result;
  }
  if (!scm_is_string(v[0]))
    pscm_fail("expected checkpoint text");
  scm_string_t *s = scm_to_ptr(v[0]);
  char *tmp = NULL;
  if (SDL_asprintf(&tmp, "%s.tmp", g->save_path) < 0)
    return SCM_FALSE;
  bool ok = SDL_SaveFile(tmp, s->data, s->length) &&
            SDL_RenamePath(tmp, g->save_path);
  SDL_free(tmp);
  return ok ? SCM_TRUE : SCM_FALSE;
}

static bool assets(Game *g) {
  const char *names[] = {"RussoOne-Regular", "VT323-Regular"};
  for (size_t i = 0; i < SDL_arraysize(names); i++) {
    char *p = path(names[i], ".ttf");
    g->fonts[i] = p ? font_load(g->renderer, p) : NULL;
    SDL_free(p);
    if (!g->fonts[i])
      return false;
  }
  for (size_t i = 0; i < SDL_arraysize(images); i++) {
    char *p = path(images[i], ".png");
    SDL_Surface *s = p ? SDL_LoadPNG(p) : NULL;
    SDL_free(p);
    if (!s)
      return false;
    g->textures[i] = SDL_CreateTextureFromSurface(g->renderer, s);
    SDL_DestroySurface(s);
    if (!g->textures[i])
      return false;
  }
  if (SDL_InitSubSystem(SDL_INIT_AUDIO))
    g->device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
  if (!g->device) {
    SDL_Log("Continuing silently: %s", SDL_GetError());
    return true;
  }
  for (size_t i = 0; i < SDL_arraysize(audio); i++) {
    Clip *c = &g->clips[i];
    SDL_AudioSpec format;
    char *p = path(audio[i], ".wav");
    bool ok = p && SDL_LoadWAV(p, &format, &c->samples, &c->length);
    SDL_free(p);
    if (!ok)
      return false;
    c->stream = SDL_CreateAudioStream(&format, NULL);
    if (!c->stream || !SDL_BindAudioStream(g->device, c->stream))
      return false;
    SDL_SetAudioStreamGain(c->stream, 1.0f);
  }
  return true;
}
static bool script(Game *g, const char *name, pscm_error *e) {
  char *p = path(name, ".scm");
  size_t len;
  char *text = p ? SDL_LoadFile(p, &len) : NULL;
  bool ok = text && !memchr(text, 0, len) &&
            pscm_eval(g->vm, p, text, NULL, e) == PSCM_OK;
  SDL_free(text);
  SDL_free(p);
  return ok;
}
static pscm_handle *retain(Game *g, const char *name, pscm_error *e) {
  scm_val proc;
  return pscm_lookup(g->vm, name, &proc, e) ? pscm_retain(g->vm, proc) : NULL;
}
static bool start(Game *g, pscm_error *e) {
  g->vm = pscm_vm_create(stdout, e);
  if (!g->vm)
    return false;
  pscm_vm_set_budget(g->vm, g->smoke ? 16000000 : 1000000);
  if (!pscm_vm_set_gc_interval(g->vm, 1024 * 1024) ||
      !pscm_register(g->vm, "image!", 7, 7, image, g, e) ||
      !pscm_register(g->vm, "sprite!", 9, 10, sprite, g, e) ||
      !pscm_register(g->vm, "rect!", 5, 5, rect, g, e) ||
      !pscm_register(g->vm, "beam!", 6, 6, beam, g, e) ||
      !pscm_register(g->vm, "disc!", 4, 4, disc, g, e) ||
      !pscm_register(g->vm, "menu-action!", 1, 1, menu_action, g, e) ||
      !pscm_register(g->vm, "reset-flight!", 2, 2, flight_reset, g, e) ||
      !pscm_register(g->vm, "add-wall!", 4, 5, wall_add, g, e) ||
      !pscm_register(g->vm, "change-wall!", 1, 3, wall_change, g, e) ||
      !pscm_register(g->vm, "add-actor!", 5, 5, add_actor, g, e) ||
      !pscm_register(g->vm, "projectile!", 7, 7, add_projectile, g, e) ||
      !pscm_register(g->vm, "pilot-contact?", 1, 1, pilot_contact, g, e) ||
      !pscm_register(g->vm, "body-contact", 1, 1, body_contact, g, e) ||
      !pscm_register(g->vm, "actor-motion", 1, 1, actor_motion, g, e) ||
      !pscm_register(g->vm, "force!", 4, 4, actor_force, g, e) ||
      !pscm_register(g->vm, "clear-view?", 4, 4, clear_view, g, e) ||
      !pscm_register(g->vm, "fly!", 6, 6, advance_flight, g, e) ||
      !pscm_register(g->vm, "text!", 7, 8, draw_text, g, e) ||
      !pscm_register(g->vm, "game-random", 0, 1, game_random, g, e) ||
      !pscm_register(g->vm, "music-gain!", 1, 1, music_gain, g, e) ||
      !pscm_register(g->vm, "stop-music!", 0, 0, stop_music, g, e) ||
      !pscm_register(g->vm, "audio!", 1, 1, play_audio, g, e) ||
      !pscm_register(g->vm, "checkpoint", 0, 1, checkpoint, g, e) ||
      !script(g, "messages", e) || !script(g, "sequence", e) ||
      !script(g, "encounters", e) || !script(g, "effects", e) ||
      !script(g, "game", e))
    return false;
  for (int i = 1; i <= 28; i++) {
    char name[16];
    SDL_snprintf(name, sizeof(name), "rm%d", i);
    if (!script(g, name, e))
      return false;
  }
  return script(g, "rmBoss", e) && script(g, "rmBossAfter", e) &&
         script(g, "rmCredits", e) && (g->tick = retain(g, "tick", e)) &&
         (g->draw = retain(g, "draw", e));
}
static bool frame(Game *g, pscm_error *e, Uint64 *present_start) {
  SDL_SetRenderDrawColor(g->renderer, 14, 10, 7, 255);
  if (!SDL_RenderClear(g->renderer) ||
      !pscm_call(g->vm, pscm_value(g->draw), 0, NULL, NULL, e))
    return false;
  if (present_start)
    *present_start = SDL_GetTicksNS();
  if (!SDL_RenderPresent(g->renderer))
    return false;
  if (g->device && g->song >= 0 && g->song < 11) {
    Clip *c = &g->clips[g->song];
    if (SDL_GetAudioStreamQueued(c->stream) < 4096 &&
        !queue_clip(c))
      return false;
  }
  return true;
}
static bool loop(Game *g, pscm_error *e, bool profile) {
  const Uint64 step = SDL_NS_PER_SECOND / 60;
  /* The display paces presentation. Physics advances in 60 Hz steps even
     when the display refreshes faster or a frame misses a refresh. */
  const bool vsync = SDL_SetRenderVSync(g->renderer, 1);
  Uint64 last = SDL_GetTicksNS(), lag = 0;
  int action = 0;
  int cycle = 0;
  for (;;) {
    Uint64 poll_start = profile ? SDL_GetTicksNS() : 0;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT)
        return true;
      if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        action = ev.button.button == SDL_BUTTON_LEFT ? 3 : 4;
      if (ev.type == SDL_EVENT_MOUSE_WHEEL && ev.wheel.y != 0)
        cycle =
            (ev.wheel.y > 0) == (ev.wheel.direction == SDL_MOUSEWHEEL_NORMAL)
                ? -1
                : 1;
      if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
        action = 4;
        switch (ev.key.key) {
        case SDLK_ESCAPE:
          return true;
        case SDLK_RETURN:
          action = 1;
          break;
        case SDLK_C:
          action = 2;
          break;
        case SDLK_SPACE:
          cycle = 1;
          break;
        case SDLK_M:
          action = 5;
          break;
        }
      }
    }
    Uint64 now = SDL_GetTicksNS();
    lag += SDL_min(now - last, step * 4);
    last = now;
    if (!vsync && lag < step) {
      SDL_DelayPrecise(step - lag);
      continue;
    }
    const bool *k = SDL_GetKeyboardState(NULL);
    float sx, sy, mx, my;
    SDL_MouseButtonFlags buttons = SDL_GetMouseState(&sx, &sy);
    if (!SDL_RenderCoordinatesFromWindow(g->renderer, sx, sy, &mx, &my))
      return false;
    unsigned ticks = (unsigned)(lag / step);
    while (lag >= step) {
      scm_val args[] = {
          scm_from_fixnum((k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT]) -
                          (k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT])),
          scm_from_fixnum((k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]) -
                          (k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP])),
          scm_from_fixnum((int)mx),
          scm_from_fixnum((int)my),
          (buttons & SDL_BUTTON_LMASK) ? SCM_TRUE : SCM_FALSE,
          cycle ? scm_from_fixnum(cycle) : SCM_FALSE,
          scm_from_fixnum(action)};
      if (!pscm_call(g->vm, pscm_value(g->tick), 7, args, NULL, e))
        return false;
      lag -= step;
      action = 0;
      cycle = 0;
    }
    Uint64 draw_start = profile ? SDL_GetTicksNS() : 0, present_start;
    if (!frame(g, e, profile ? &present_start : NULL))
      return false;
    if (profile) {
      Uint64 end = SDL_GetTicksNS();
      if (present_start - poll_start > step || end - poll_start > step * 3 / 2)
        fprintf(stderr, "Cavern slow frame (%u ticks): input %.2f, update %.2f, "
                        "draw %.2f, present/audio %.2f ms\n",
                ticks, (now - poll_start) / 1e6, (draw_start - now) / 1e6,
                (present_start - draw_start) / 1e6, (end - present_start) / 1e6);
    }
  }
}
int main(int argc, char **argv) {
  Game g = {.song = -1};
  const char *test_script = NULL;
  if (argc == 2) {
    if (!strcmp(argv[1], "--smoke-test"))
      test_script = "smoke";
    else if (!strcmp(argv[1], "--web-replay"))
      test_script = "web-replay";
    else if (!strcmp(argv[1], "--boss-fight"))
      test_script = "boss-fight";
  }
  g.smoke = test_script != NULL;
  pscm_error e = {0};
  bool ok =
      SDL_Init(SDL_INIT_VIDEO) &&
      SDL_CreateWindowAndRenderer("CAVERN", 1152, 768, SDL_WINDOW_RESIZABLE,
                                  &g.window, &g.renderer) &&
      SDL_SetRenderLogicalPresentation(g.renderer, WIDTH, HEIGHT,
                                       SDL_LOGICAL_PRESENTATION_LETTERBOX) &&
      SDL_SetRenderDrawBlendMode(g.renderer, SDL_BLENDMODE_BLEND);
  if (ok && !g.smoke) {
    char *dir = SDL_GetPrefPath("PlagueScheme", "Cavern");
    if (dir)
      SDL_asprintf(&g.save_path, "%scheckpoint.scm", dir);
    SDL_free(dir);
  }
  if (ok)
    ok = assets(&g) && start(&g, &e) && frame(&g, &e, NULL);
  if (ok)
    ok = g.smoke
             ? script(&g, test_script, &e) && pscm_vm_collect(g.vm) && frame(&g, &e, NULL)
             : loop(&g, &e, argc == 2 && !strcmp(argv[1], "--profile"));
  if (!ok)
    fprintf(stderr, "Cavern: %s\n", e.message[0] ? e.message : SDL_GetError());
  pscm_release(g.tick);
  pscm_release(g.draw);
  pscm_vm_destroy(g.vm);
  flight_destroy(g.flight);
  for (size_t i = 0; i < SDL_arraysize(g.clips); i++) {
    SDL_DestroyAudioStream(g.clips[i].stream);
    SDL_free(g.clips[i].samples);
  }
  if (g.device)
    SDL_CloseAudioDevice(g.device);
  for (size_t i = 0; i < SDL_arraysize(g.textures); i++)
    SDL_DestroyTexture(g.textures[i]);
  for (size_t i = 0; i < SDL_arraysize(g.fonts); i++)
    font_free(g.fonts[i]);
  SDL_free(g.save_path);
  SDL_DestroyRenderer(g.renderer);
  SDL_DestroyWindow(g.window);
  SDL_Quit();
  return ok ? 0 : 1;
}
