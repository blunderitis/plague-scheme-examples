#ifndef CAVERN_FONT_H
#define CAVERN_FONT_H

#include <SDL3/SDL.h>
typedef struct Font Font;
Font *font_load(SDL_Renderer *renderer, const char *path);
void font_free(Font *font);
bool font_draw(Font *font, SDL_Renderer *renderer, const char *text, float x,
               float y, float size, Uint8 opacity, float center_width,
               Uint32 tint);

#endif
