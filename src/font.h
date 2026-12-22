#pragma once

#include <string>
#include <unordered_map>

#include "build_target.h"
#include "color.h"

using std::string;
using std::unordered_map;

// glyphs of one font at one pixel size, packed into a single texture
class font_atlas {
 public:
  bool load(SDL_Renderer* renderer, const unsigned char* data, int px_size);

  void draw(SDL_Renderer* renderer, const string& msg, float x, float y, const colorRGB& col,
            unsigned char alpha) const;
  SDL_FPoint measure(const string& msg) const;

 private:
  static constexpr int FIRST_CODEPOINT = 32;
  static constexpr int CODEPOINT_COUNT = 255;
  static constexpr int ATLAS_WIDTH = 512;
  static constexpr int PADDING = 2;

  struct glyph {
    SDL_FRect src = {0, 0, 0, 0};
    int offset_x = 0;
    int offset_y = 0;
    int advance = 0;
  };

  // falls back to '?' for codepoints outside the atlas
  const glyph* find_glyph(Uint32 codepoint) const;

  unordered_map<Uint32, glyph> glyphs;
  SDL_Texture* texture = nullptr;
  int size = 0;
};
