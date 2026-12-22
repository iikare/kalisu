#include "wrap.h"

#include <cmath>

#include "define.h"

namespace {

// fills a convex polygon with edges faded over one pixel, as SDL_Renderer has no antialiasing
template <int N>
void fill_convex(const SDL_FPoint (&pts)[N], const colorRGB& col, float alpha) {
  float area = 0;
  for (int i = 0; i < N; ++i) {
    const SDL_FPoint& a = pts[i];
    const SDL_FPoint& b = pts[(i + 1) % N];
    area += a.x * b.y - b.x * a.y;
  }
  if (area == 0) {
    return;
  }
  float side = area > 0 ? 1.0f : -1.0f;

  SDL_FPoint normals[N];
  for (int i = 0; i < N; ++i) {
    const SDL_FPoint& a = pts[i];
    const SDL_FPoint& b = pts[(i + 1) % N];
    float len = std::hypot(b.x - a.x, b.y - a.y);
    if (len == 0) {
      return;
    }
    normals[i] = {side * (b.y - a.y) / len, side * (a.x - b.x) / len};
  }

  SDL_FColor solid = {static_cast<float>(col.r / 255), static_cast<float>(col.g / 255),
                      static_cast<float>(col.b / 255), alpha / 255};
  SDL_FColor clear = solid;
  clear.a = 0;

  // inner ring first, then outer ring
  SDL_Vertex verts[2 * N];
  for (int i = 0; i < N; ++i) {
    const SDL_FPoint& n0 = normals[(i + N - 1) % N];
    const SDL_FPoint& n1 = normals[i];
    float miter = 0.5f / (1.0f + n0.x * n1.x + n0.y * n1.y);
    float dx = (n0.x + n1.x) * miter;
    float dy = (n0.y + n1.y) * miter;
    verts[i] = {{pts[i].x - dx, pts[i].y - dy}, solid, {0, 0}};
    verts[N + i] = {{pts[i].x + dx, pts[i].y + dy}, clear, {0, 0}};
  }

  int indices[3 * (N - 2) + 6 * N];
  int ct = 0;
  for (int i = 1; i < N - 1; ++i) {
    indices[ct++] = 0;
    indices[ct++] = i;
    indices[ct++] = i + 1;
  }
  for (int i = 0; i < N; ++i) {
    int j = (i + 1) % N;
    for (int v : {i, j, N + j, i, N + j, N + i}) {
      indices[ct++] = v;
    }
  }
  SDL_RenderGeometry(ctr.get_renderer(), nullptr, verts, 2 * N, indices, ct);
}

}  // namespace

void clearBackground(const colorRGB& col) {
  SDL_SetRenderDrawColor(ctr.get_renderer(), col.r, col.g, col.b, 255);
  SDL_RenderClear(ctr.get_renderer());
}

void drawRectangle(float x, float y, float w, float h, const colorRGB& col, unsigned char alpha) {
  SDL_FRect r = {x, y, w, h};
  SDL_SetRenderDrawColor(ctr.get_renderer(), col.r, col.g, col.b, alpha);
  SDL_RenderFillRect(ctr.get_renderer(), &r);
}

void drawLine(float xi, float yi, float xf, float yf, const colorRGB& col) {
  drawLineEx(xi, yi, xf, yf, 1, col);
}

void drawLineEx(float xi, float yi, float xf, float yf, float thick, const colorRGB& col,
                unsigned char alpha) {
  float len = std::hypot(xf - xi, yf - yi);
  if (len == 0 || thick <= 0) {
    return;
  }
  // lines under a pixel wide are drawn a pixel wide and fainter
  float width = std::fmax(thick, 1.0f);
  float nx = (yi - yf) / len * width / 2;
  float ny = (xf - xi) / len * width / 2;
  SDL_FPoint pts[4] = {{xi + nx, yi + ny}, {xf + nx, yf + ny}, {xf - nx, yf - ny}, {xi - nx, yi - ny}};
  fill_convex(pts, col, alpha * std::fmin(thick, 1.0f));
}

void drawTriangle(const SDL_FPoint& v1, const SDL_FPoint& v2, const SDL_FPoint& v3, const colorRGB& col) {
  SDL_FPoint pts[3] = {v1, v2, v3};
  fill_convex(pts, col, 255);
}

void drawTextureEx(const page_texture& tex, const SDL_FPoint& pos) {
  if (tex.tex == nullptr) {
    return;
  }
  // whole pixels, so filtering doesn't blur the page
  SDL_FRect dest = {std::round(pos.x), std::round(pos.y), static_cast<float>(tex.tex_width),
                    static_cast<float>(tex.tex_height)};
  SDL_RenderTexture(ctr.get_renderer(), tex.tex, nullptr, &dest);
}

bool isKeyPressed(SDL_Scancode key) { return ctr.key_pressed(key); }

bool isKeyDown(SDL_Scancode key) { return SDL_GetKeyboardState(nullptr)[key]; }

ostream& operator<<(ostream& out, const SDL_FPoint& vec) {
  out << "{" << vec.x << ", " << vec.y << "} (vec2)";
  return out;
}
