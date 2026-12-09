#include "font.h"
#include <math.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

enum { ATLAS = 1024, EM = 64, FIRST = 32, COUNT = 95 };
struct Font {
  SDL_Texture *texture;
  stbtt_packedchar glyphs[COUNT];
  float ascent, line_height;
};

void font_free(Font *font) {
  if (font) {
    SDL_DestroyTexture(font->texture);
    SDL_free(font);
  }
}

Font *font_load(SDL_Renderer *renderer, const char *path) {
  Font *font = SDL_calloc(1, sizeof(*font));
  unsigned char *file = SDL_LoadFile(path, NULL);
  unsigned char *bitmap = SDL_malloc(ATLAS * ATLAS);
  SDL_Surface *surface =
      SDL_CreateSurface(ATLAS, ATLAS, SDL_PIXELFORMAT_RGBA32);
  stbtt_fontinfo info;
  stbtt_pack_context pack;
  bool ok = font && file && bitmap && surface &&
            stbtt_InitFont(&info, file, 0) &&
            stbtt_PackBegin(&pack, bitmap, ATLAS, ATLAS, 0, 1, NULL);
  if (ok) {
    ok = stbtt_PackFontRange(&pack, file, 0, STBTT_POINT_SIZE(EM), FIRST, COUNT,
                             font->glyphs);
    stbtt_PackEnd(&pack);
  }
  if (ok) {
    int ascent, descent, gap;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
    float scale = stbtt_ScaleForMappingEmToPixels(&info, EM);
    font->ascent = ascent * scale;
    font->line_height = (ascent - descent + gap) * scale;
    for (int y = 0; y < ATLAS; y++) {
      Uint8 *row = (Uint8 *)surface->pixels + y * surface->pitch;
      for (int x = 0; x < ATLAS; x++) {
        row[4 * x] = row[4 * x + 1] = row[4 * x + 2] = 255;
        row[4 * x + 3] = bitmap[y * ATLAS + x];
      }
    }
    font->texture = SDL_CreateTextureFromSurface(renderer, surface);
    ok = font->texture != NULL;
  }
  SDL_free(file);
  SDL_free(bitmap);
  SDL_DestroySurface(surface);
  if (!ok) {
    font_free(font);
    return NULL;
  }
  return font;
}

bool font_draw(Font *font, SDL_Renderer *renderer, const char *text, float x,
               float y, float size, Uint8 opacity, float center_width,
               Uint32 tint) {
  if (!SDL_SetTextureAlphaMod(font->texture, opacity) ||
      !SDL_SetTextureColorMod(font->texture, (tint >> 16) & 255,
                              (tint >> 8) & 255, tint & 255))
    return false;
  float scale = size / EM;
  float baseline = y + font->ascent * scale;
  while (*text) {
    const char *end = text;
    float width = 0;
    while (*end && *end != '\n') {
      unsigned c = (unsigned char)*end++;
      if (c >= FIRST && c < FIRST + COUNT)
        width += roundf(font->glyphs[c - FIRST].xadvance * scale * 2) / 2;
    }
    float pen = x + (center_width > 0 ? (center_width - width) / 2 : 0);
    while (text < end) {
      unsigned c = (unsigned char)*text++;
      if (c < FIRST || c >= FIRST + COUNT)
        continue;
      const stbtt_packedchar *g = &font->glyphs[c - FIRST];
      SDL_FRect src = {g->x0, g->y0, g->x1 - g->x0, g->y1 - g->y0};
      SDL_FRect dst = {pen + g->xoff * scale, baseline + g->yoff * scale,
                       src.w * scale, src.h * scale};
      if (src.w && src.h &&
          !SDL_RenderTexture(renderer, font->texture, &src, &dst))
        return false;
      pen += roundf(g->xadvance * scale * 2) / 2;
    }
    if (*text)
      text++;
    baseline += font->line_height * scale;
  }
  return true;
}
