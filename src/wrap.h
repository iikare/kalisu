#pragma once

#include <string>

#include "box.h"
#include "build_target.h"
#include "color.h"

using std::string;

// page texture with its size in pixels
struct page_texture {
  SDL_Texture* tex;
  int width;
  int height;
};

void clearBackground(const colorRGB& col);

void drawRectangle(float x, float y, float w, float h, const colorRGB& col, unsigned char alpha = 255);
void drawLine(float xi, float yi, float xf, float yf, const colorRGB& col);
void drawLineEx(float xi, float yi, float xf, float yf, float thick, const colorRGB& col,
                unsigned char alpha = 255);

void drawTriangle(const SDL_FPoint& v1, const SDL_FPoint& v2, const SDL_FPoint& v3, const colorRGB& col);

void drawTextureEx(const page_texture& tex, const SDL_FPoint& pos, float scale = 1.0f);

// true only in the frame the key went down
bool isKeyPressed(SDL_Scancode key);
template <class... U>
bool isKeyPressed(SDL_Scancode key, U... keys) {
  return isKeyPressed(key) || isKeyPressed(keys...);
}

bool isKeyDown(SDL_Scancode key);
template <class... U>
bool isKeyDown(SDL_Scancode key, U... keys) {
  return isKeyDown(key) || isKeyDown(keys...);
}

ostream& operator<<(ostream& out, const SDL_FPoint& vec);
