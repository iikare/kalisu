#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "asset.h"
#include "build_target.h"
#include "color.h"
#include "data.h"
#include "font.h"
#include "io.h"
#include "text.h"
#include "wrap.h"

extern vector<asset> assetSet;

using std::make_pair;
using std::map;
using std::pair;
using std::string;
using std::unordered_map;
using std::vector;

class controller {
 public:
  bool init(vector<asset>& asset_set);
  void load(string fp);
  void update();
  void unload();
  void close();
  void begin() {
    frame_start = SDL_GetTicksNS();
    clearBackground(bg_col);
  }
  void end();

  bool loaded() { return load_flag; }

  void update_title(const string& file_path = "");

  bool run() { return !close_flag; }
  void set_close() { close_flag = true; }

  const font_atlas& get_font(const string& id, int size);

  SDL_Renderer* get_renderer() { return renderer; }

  bool key_pressed(SDL_Scancode key) { return keys_pressed[key]; }
  // first key that went down this frame, SDL_SCANCODE_UNKNOWN if none did
  SDL_Scancode first_key_pressed() { return first_key; }
  bool left_click() { return left_pressed; }
  float wheel_move() { return wheel; }

  void open_dialog() { open_file.dialog(window); }

  unsigned int get_w() { return width; }
  unsigned int get_h() { return height; }
  float get_total_height() {
    float total = 0;
    for (const auto& p : pages) {
      total += p.height * (get_w() / (float)p.width);
    }
    return total;
  }

  // renders the page at window width if it isn't already
  void draw_page(int idx, float y);
  void release_page(int idx);

  void render_info();
  void render_hatch(int y, int h, int w);

  void find_system_breakpoints();

  vector<page_texture> pages;
  vector<vector<pair<int, int>>> staves;
  vector<vector<pair<int, int>>> systems;
  vector<vector<int>> breakpoints;
  vector<vector<int>> mark_count;

  ioController open_file = ioController("pdf", "pdf");

  textController text;

  colorRGB text_col = colorRGB(10, 10, 10);
  colorRGB bg_col = colorRGB(240, 240, 240);
  colorRGB menu_col = colorRGB(222, 222, 222);
  colorRGB icon_col = colorRGB(34, 115, 150);
  colorRGB system_col = colorRGB(255, 0, 0);

  static constexpr int info_width = 500;
  static constexpr int info_height = 55;

 private:
  void init_data(const vector<asset>& asset_set);
  void find_staves(vector<int> b_ct, int w);
  void render_page(int idx);
  int find_optimal_breakpoint(int page, int start, int end);

  string file_path;

  constexpr static float DPI_SCALE = 4.0f;

  fz_context* ctx;
  fz_document* doc;
  int page_ct;

  bool load_flag = false;

  unsigned int width = W_WIDTH;
  unsigned int height = W_HEIGHT;

  void update_events();
  void update_dropped_files();
  void update_fps();

  SDL_Window* window = nullptr;
  SDL_Renderer* renderer = nullptr;

  SDL_DisplayID c_mon = 0;
  Uint64 frame_ns = 0;
  Uint64 frame_start = 0;

  bool keys_pressed[SDL_SCANCODE_COUNT] = {};
  SDL_Scancode first_key = SDL_SCANCODE_UNKNOWN;
  bool left_pressed = false;
  float wheel = 0;

  vector<string> dropped_files;
  bool drop_complete = false;

  bool close_flag = false;

  unordered_map<string, pair<asset, map<int, font_atlas>>> fontMap;
};
