#include "font.h"

#include <algorithm>
#include <vector>

#include "data.h"
#include "log.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

using std::max;
using std::vector;

bool font_atlas::load(SDL_Renderer* renderer, const unsigned char* data, int px_size) {
  size = px_size;

  stbtt_fontinfo info;
  if (!stbtt_InitFont(&info, data, 0)) {
    logW(LL_CRIT, "unable to read font data");
    return false;
  }

  float scale = stbtt_ScaleForPixelHeight(&info, px_size);
  int ascent = 0;
  stbtt_GetFontVMetrics(&info, &ascent, nullptr, nullptr);
  int baseline = static_cast<int>(ascent * scale);

  struct bitmap {
    unsigned char* data;
    int x, y, w, h;
  };
  vector<bitmap> bitmaps;

  int pen_x = PADDING;
  int pen_y = PADDING;
  int row_h = 0;

  for (int cp = FIRST_CODEPOINT; cp < FIRST_CODEPOINT + CODEPOINT_COUNT; ++cp) {
    int index = stbtt_FindGlyphIndex(&info, cp);
    if (index == 0) {
      continue;
    }

    glyph g;
    int advance = 0;
    stbtt_GetGlyphHMetrics(&info, index, &advance, nullptr);
    g.advance = static_cast<int>(advance * scale);

    int w = 0;
    int h = 0;
    unsigned char* pixels =
        stbtt_GetGlyphBitmap(&info, scale, scale, index, &w, &h, &g.offset_x, &g.offset_y);
    g.offset_y += baseline;

    if (pixels != nullptr) {
      if (pen_x + w + PADDING > ATLAS_WIDTH) {
        pen_x = PADDING;
        pen_y += row_h + PADDING;
        row_h = 0;
      }
      g.src = {static_cast<float>(pen_x), static_cast<float>(pen_y), static_cast<float>(w),
               static_cast<float>(h)};
      bitmaps.push_back({pixels, pen_x, pen_y, w, h});
      pen_x += w + PADDING;
      row_h = max(row_h, h);
    }
    glyphs[cp] = g;
  }

  SDL_Surface* surface = SDL_CreateSurface(ATLAS_WIDTH, pen_y + row_h + PADDING, SDL_PIXELFORMAT_RGBA32);
  if (surface != nullptr) {
    // white everywhere, so filtering at glyph edges only blends alpha
    SDL_FillSurfaceRect(surface, nullptr, SDL_MapSurfaceRGBA(surface, 255, 255, 255, 0));
    for (const auto& b : bitmaps) {
      for (int y = 0; y < b.h; ++y) {
        Uint8* row = static_cast<Uint8*>(surface->pixels) + (b.y + y) * surface->pitch + b.x * 4;
        for (int x = 0; x < b.w; ++x) {
          row[x * 4 + 3] = b.data[y * b.w + x];
        }
      }
    }
    texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
  }

  for (const auto& b : bitmaps) {
    stbtt_FreeBitmap(b.data, nullptr);
  }

  if (texture == nullptr) {
    logW(LL_CRIT, "unable to create font texture:", SDL_GetError());
    return false;
  }
  SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
  return true;
}

const font_atlas::glyph* font_atlas::find_glyph(Uint32 codepoint) const {
  auto it = glyphs.find(codepoint);
  if (it == glyphs.end()) {
    it = glyphs.find('?');
  }
  return it == glyphs.end() ? nullptr : &it->second;
}

void font_atlas::draw(SDL_Renderer* renderer, const string& msg, float x, float y, const colorRGB& col,
                      unsigned char alpha) const {
  if (texture == nullptr) {
    return;
  }
  SDL_SetTextureColorMod(texture, col.r, col.g, col.b);
  SDL_SetTextureAlphaMod(texture, alpha);

  const char* str = msg.c_str();
  while (Uint32 cp = SDL_StepUTF8(&str, nullptr)) {
    const glyph* g = find_glyph(cp);
    if (g == nullptr) {
      continue;
    }
    if (g->src.w > 0) {
      SDL_FRect dst = {x + g->offset_x, y + g->offset_y, g->src.w, g->src.h};
      SDL_RenderTexture(renderer, texture, &g->src, &dst);
    }
    x += g->advance + TEXT_SPACING;
  }
}

SDL_FPoint font_atlas::measure(const string& msg) const {
  float width = 0;
  const char* str = msg.c_str();
  while (Uint32 cp = SDL_StepUTF8(&str, nullptr)) {
    const glyph* g = find_glyph(cp);
    if (g != nullptr) {
      width += g->advance + TEXT_SPACING;
    }
  }
  return {width, static_cast<float>(size)};
}
