#include "controller.h"

#include "aghdef.h"
#include "log.h"
#include "misc.h"
#include "wrap.h"

using std::max;
using std::min;

bool controller::init(vector<asset>& asset_set) {
  // leave ctrl-c to the default handler
  SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
  SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
  SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    logW(LL_CRIT, "unable to initialize SDL:", SDL_GetError());
    return false;
  }

  SDL_WindowFlags flags = 0;
// allow resizing of window on windows
#if defined(TARGET_WIN)
  flags |= SDL_WINDOW_RESIZABLE;
#endif

  const string window_title = string(W_NAME) + " " + string(W_VER);
  if (!SDL_CreateWindowAndRenderer(window_title.c_str(), width, height, flags, &window, &renderer)) {
    logW(LL_CRIT, "unable to create window:", SDL_GetError());
    return false;
  }
  SDL_SetWindowMinimumSize(window, W_WIDTH, W_HEIGHT);
  SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
  SDL_SetRenderVSync(renderer, 1);

  update_fps();

  init_data(asset_set);
  text.init();
  return true;
}

void controller::init_data(const vector<asset>& asset_set) {
  for (const auto& item : asset_set) {
    switch (item.assetType) {
      using enum ASSET;
      case FONT:
        fontMap.insert(make_pair(item.assetName, make_pair(item, map<int, font_atlas>())));
        break;
      default:
        // these items aren't statically loaded
        break;
    }
  }
}

const font_atlas& controller::get_font(const string& id, int size) {
  // find if a font with this id exists
  auto fit = fontMap.find(id);
  if (fit == fontMap.end()) {
    logW(LL_CRIT, "invalid font id -", id);
    // return nullptr;
    fit = fontMap.begin();
  }

  // if this font exists, find map of font size to font pointer
  auto it = fit->second.second.find(size);
  if (it == fit->second.second.end()) {
    // if end is reached, this font combination doesn't exist and needs to be
    // created

    asset& tmpFontAsset = fit->second.first;
    font_atlas tmp;
    tmp.load(renderer, tmpFontAsset.data, size);

    fit->second.second.insert(make_pair(size, tmp));

    // it = fontMap.find(size);
  }

  return fit->second.second.find(size)->second;
}

void controller::load(string fp) {
  logW(LL_INFO, "loading", fp);
  auto start = std::chrono::high_resolution_clock::now();

  if (!isValidPath(fp)) {
    logW(LL_WARN, "invalid file:", fp);
    return;
  }

  if (load_flag) {
    unload();
  }
  ctx = fz_new_context(NULL, NULL, FZ_STORE_UNLIMITED);
  fz_register_document_handlers(ctx);
  doc = fz_open_document(ctx, fp.c_str());
  page_ct = fz_count_pages(ctx, doc);

  for (int i = 0; i < page_ct; i++) {
    fz_page* page_ref = fz_load_page(ctx, doc, i);

    fz_rect rect = fz_bound_page(ctx, page_ref);
    float doc_width = rect.x1 - rect.x0;
    float doc_height = rect.y1 - rect.y0;

    const float page_limit_w = 4000.0f;
    float final_scale = DPI_SCALE;

    float scaled_width = doc_width * DPI_SCALE;
    float scaled_height = doc_height * DPI_SCALE;

    if (scaled_width > page_limit_w || scaled_height > page_limit_w) {
      float width_scale = page_limit_w / doc_width;
      float height_scale = page_limit_w / doc_height;

      final_scale = (width_scale < height_scale) ? width_scale : height_scale;
    }

    fz_matrix ctm = fz_scale(final_scale, final_scale);
    fz_pixmap* pix = fz_new_pixmap_from_page(ctx, page_ref, ctm, fz_device_rgb(ctx), 0);

    vector<int> b_ct_by_row(pix->h, 0);
    // logQ(pix->h);
    unsigned char* pixels = pix->samples;

    constexpr unsigned int b_thr = 128;
    // constexpr float ln_thr = 0.75f;
    for (int y = 0; y < pix->h; y++) {
      int b_ct = 0;
      for (int x = 0; x < pix->w; x++) {
        int idx = (y * pix->w + x) * 3;
        if (pixels[idx] < b_thr && pixels[idx + 1] < b_thr && pixels[idx + 2] < b_thr) {
          b_ct++;
        }
      }

      b_ct_by_row[y] = b_ct;
    }
    mark_count.push_back(b_ct_by_row);

    find_staves(b_ct_by_row, pix->w);
    // logQ(b_ct_by_row);

    pages.push_back({pix->w, pix->h});

    fz_drop_pixmap(ctx, pix);
    fz_drop_page(ctx, page_ref);
  }

  find_system_breakpoints();
  load_flag = true;

  update_title(fp);

  logW(LL_INFO, "staves      |", inner_vec_ct(staves));
  logW(LL_INFO, "systems     |", inner_vec_ct(systems));
  logW(LL_INFO, "breakpoints |", inner_vec_ct(breakpoints));
  debug_time(start, "load");
}

void controller::draw_page(int idx, float y) {
  if (pages[idx].tex_width != static_cast<int>(width)) {
    render_page(idx);
  }
  drawTextureEx(pages[idx], {0, y});
}

void controller::render_page(int idx) {
  release_page(idx);

  page_texture& page = pages[idx];
  page.tex_width = width;
  page.tex_height = std::ceil(page.height * (width / static_cast<float>(page.width)));

  fz_page* page_ref = fz_load_page(ctx, doc, idx);
  fz_rect bounds = fz_bound_page(ctx, page_ref);
  float scale = width / (bounds.x1 - bounds.x0);
  fz_matrix ctm = fz_concat(fz_translate(-bounds.x0, -bounds.y0), fz_scale(scale, scale));

  fz_pixmap* pix = fz_new_pixmap(ctx, fz_device_rgb(ctx), page.tex_width, page.tex_height, nullptr, 0);
  fz_clear_pixmap_with_value(ctx, pix, 255);
  fz_device* dev = fz_new_draw_device(ctx, ctm, pix);
  fz_run_page(ctx, page_ref, dev, fz_identity, nullptr);
  fz_close_device(ctx, dev);
  fz_drop_device(ctx, dev);

  SDL_Surface* surface =
      SDL_CreateSurfaceFrom(pix->w, pix->h, SDL_PIXELFORMAT_RGB24, pix->samples, pix->stride);
  if (surface != nullptr) {
    page.tex = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
  }
  if (page.tex == nullptr) {
    logW(LL_WARN, "unable to create texture for page", idx + 1, "-", SDL_GetError());
  }

  fz_drop_pixmap(ctx, pix);
  fz_drop_page(ctx, page_ref);
}

void controller::release_page(int idx) {
  SDL_DestroyTexture(pages[idx].tex);
  pages[idx].tex = nullptr;
  pages[idx].tex_width = 0;
}

void controller::update_title(const string& file_path) {
  std::filesystem::path p(file_path);
  const string window_title =
      string(W_NAME) + " " + string(W_VER) + (file_path == "" ? "" : " - " + p.filename().string());
  // logQ(window_title);
  SDL_SetWindowTitle(window, window_title.c_str());
}

void controller::find_staves(vector<int> b_ct, int w) {
  vector<int> lines;

  int threshold = static_cast<int>(w * 0.70f);

  for (unsigned int i = 0; i < b_ct.size(); ++i) {
    if (b_ct[i] >= threshold) {
      int start = i;
      while (i < b_ct.size() && b_ct[i] >= threshold) {
        i++;
      }
      int end = i - 1;

      int thickness = end - start + 1;
      if (thickness >= 1 && thickness < 15) {
        lines.push_back(start + (thickness / 2));
      }
    }
  }

  vector<pair<int, int>> page_staves;
  vector<pair<int, int>> page_systems;

  if (lines.size() < 5) {
    staves.push_back({{0, 0}});
    systems.push_back({{0, 0}});
    return;
  }

  size_t i = 0;
  while (i + 4 < lines.size()) {
    int g1 = lines[i + 1] - lines[i];
    int g2 = lines[i + 2] - lines[i + 1];
    int g3 = lines[i + 3] - lines[i + 2];
    int g4 = lines[i + 4] - lines[i + 3];

    float avg_gap = (g1 + g2 + g3 + g4) / 4.0f;
    float tol = avg_gap * 0.15f;

    bool spacing_ok = (abs(g1 - avg_gap) <= tol && abs(g2 - avg_gap) <= tol && abs(g3 - avg_gap) <= tol &&
                       abs(g4 - avg_gap) <= tol);

    if (spacing_ok && avg_gap > 3.0f) {
      page_staves.push_back({lines[i], lines[i + 4]});
      i += 5;
    }
    else {
      i++;
    }
  }

  staves.push_back(page_staves);

  for (unsigned int s = 0; s < page_staves.size(); s += 2) {
    pair<int, int> p = make_pair(page_staves[s].first, 0);

    if (s + 1 >= page_staves.size()) {
      p.second = page_staves.back().second;
    }
    else {
      p.second = page_staves[s + 1].second;
    }
    page_systems.push_back(p);
  }
  systems.push_back(page_systems);
}

int controller::find_optimal_breakpoint(int page, int start, int end) {
  vector<int> mark_idx;

  for (int y = start; y <= end; ++y) {
    if (mark_count[page][y] != 0) {
      mark_idx.push_back(y);
    }
  }

  int virtual_left = start - 1;

  if (mark_idx.empty()) {
    return start + (end - start) / 2;
  }

  int max_dist = -1;
  int best_y = start;

  int left = virtual_left;
  int right = mark_idx.front();
  int mid = left + (right - left) / 2;
  best_y = max(start, mid);
  max_dist = best_y - left;

  for (size_t i = 0; i < mark_idx.size() - 1; ++i) {
    int left = mark_idx[i];
    int right = mark_idx[i + 1];

    int mid = left + (right - left) / 2;
    int dist = mid - left;

    if (dist > max_dist) {
      max_dist = dist;
      best_y = mid;
    }
  }

  left = mark_idx.back();
  right = end + 1;
  mid = left + (right - left) / 2;
  int dist = mid - left;

  if (dist > max_dist) {
    max_dist = dist;
    best_y = min(end, mid);
  }

  return best_y;
}

void controller::find_system_breakpoints() {
  for (unsigned int p = 0; p < pages.size(); ++p) {
    // logQ(systems[p]);
    const auto& tex = ctr.pages[p];
    float page_h = (float)tex.height;

    vector<int> page_breakpoints = {0};

    if (systems[p].size()) {
      page_breakpoints[0] = find_optimal_breakpoint(p, 0, systems[p][0].first);
    }

    for (unsigned int sys = 0; sys < systems[p].size(); ++sys) {
      if (!sys) {
        continue;
      }
      // logQ(systems[p][sys-1].second, systems[p][sys].first,
      //(systems[p][sys-1].second + systems[p][sys].first)/2);

      int breakpoint = (systems[p][sys - 1].second + systems[p][sys].first) / 2;
      int breakpoint_opt = find_optimal_breakpoint(p, systems[p][sys - 1].second, breakpoint + 1);
      int breakpoint_thr = 10;
      if (breakpoint_opt - systems[p][sys - 1].second > breakpoint_thr) {
        breakpoint = breakpoint_opt;
      }

      // logQ(mark_count[p][breakpoint]);
      page_breakpoints.push_back(breakpoint);
    }

    if (p == pages.size() - 1) {
      page_breakpoints.push_back(page_h);
    }

    int last_system_end = systems[p].empty() ? 0 : systems[p].back().second;
    page_breakpoints.push_back(find_optimal_breakpoint(p, last_system_end, page_h - 1));

    breakpoints.push_back(page_breakpoints);
  }
}

void controller::update_fps() {
  SDL_DisplayID mon = SDL_GetDisplayForWindow(window);
  if (c_mon != mon || frame_ns == 0) {
    c_mon = mon;
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(mon);
    float rate = mode != nullptr && mode->refresh_rate > 0 ? mode->refresh_rate : 60.0f;
    frame_ns = static_cast<Uint64>(SDL_NS_PER_SECOND / rate);
  }
}

void controller::end() {
  SDL_RenderPresent(renderer);

  // a frame far shorter than the refresh interval means vsync isn't in effect
  Uint64 spent = SDL_GetTicksNS() - frame_start;
  if (spent < frame_ns * 3 / 4) {
    SDL_DelayPrecise(frame_ns - spent);
  }
}

void controller::update() {
  update_events();

  int w = 0;
  int h = 0;
  if (SDL_GetRenderOutputSize(renderer, &w, &h) && w > 0 && h > 0) {
    width = w;
    height = h;
  }

  update_fps();
  update_dropped_files();
  open_file.update();
}

void controller::update_events() {
  std::fill(std::begin(keys_pressed), std::end(keys_pressed), false);
  first_key = SDL_SCANCODE_UNKNOWN;
  left_pressed = false;
  wheel = 0;

  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    switch (event.type) {
      case SDL_EVENT_QUIT:
        set_close();
        break;
      case SDL_EVENT_KEY_DOWN:
        if (event.key.repeat) {
          break;
        }
        if (event.key.scancode == SDL_SCANCODE_F7) {
          set_close();
        }
        keys_pressed[event.key.scancode] = true;
        if (first_key == SDL_SCANCODE_UNKNOWN) {
          first_key = event.key.scancode;
        }
        break;
      case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_LEFT) {
          left_pressed = true;
        }
        break;
      case SDL_EVENT_MOUSE_WHEEL:
        wheel += event.wheel.y;
        break;
      case SDL_EVENT_DROP_FILE:
        dropped_files.push_back(event.drop.data);
        break;
      case SDL_EVENT_DROP_COMPLETE:
        drop_complete = true;
        break;
      default:
        break;
    }
  }
}

void controller::update_dropped_files() {
  if (!drop_complete) {
    return;
  }
  drop_complete = false;

  constexpr size_t dropLimit = 1;
  if (dropped_files.size() > dropLimit) {
    logW(LL_WARN, "excess files dropped - max:", dropLimit);
  }

  for (size_t idx = 0; idx < min(dropLimit, dropped_files.size()); ++idx) {
    if (isValidExtension(getExtension(dropped_files[idx]))) {
      // logQ("valid dropped file:", dropped_files[idx]);
      load(dropped_files[idx]);
      break;
    }
  }
  dropped_files.clear();
}

void controller::unload() {
  for (auto& p : pages) {
    SDL_DestroyTexture(p.tex);
  }
  pages.clear();
  staves.clear();
  systems.clear();
  breakpoints.clear();
  mark_count.clear();

  if (load_flag) {
    fz_drop_document(ctx, doc);
    fz_drop_context(ctx);
  }
  load_flag = false;
}

void controller::close() {
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
}

void controller::render_hatch(int y, int h, int w) {
  int line_spacing = ctr.get_w() * 4.0f / W_WIDTH;
  int hatch_thickness = ctr.get_w() * 1.0f / W_WIDTH;
  int offset = ctr.get_w() * 3.0f / W_WIDTH;
  int line_thr = ctr.get_w() * (2.0f * (offset + 2)) / W_WIDTH;

  if (h < line_thr) {
    drawLineEx(0, y + h / 2.0f, (float)w, y + h / 2.0f, 1, ctr.system_col);
    return;
  }

  y += offset;
  h -= 2 * offset;

  for (int i = -h; i <= w; i += line_spacing) {
    float x_start = (float)i;
    float y_start = (float)y;
    float x_end = (float)(i + h);
    float y_end = (float)(y + h);

    if (x_start < 0) {
      y_start += (0 - x_start);
      x_start = 0;
    }
    if (x_start > w) {
      continue;
    }
    if (x_end > w) {
      y_end -= (x_end - w);
      x_end = (float)w;
    }
    if (x_end < 0) {
      continue;
    }

    if (y_start < y_end) {
      drawLineEx(x_start, y_start, x_end, y_end, (float)hatch_thickness, ctr.system_col);
    }
  }
}
void controller::render_info() {
  const int infoSideMargin = get_w() - info_width;
  const int infoTopMargin = get_h() - info_height;
  drawRectangle(infoSideMargin / 2.0f, infoTopMargin / 2.0f, info_width, info_height, menu_col);

  static constexpr int iconTextSize = 30;
  static constexpr double borderMargin = 20;

  const string copySym = "©";
  const string copy = " iika-re 2020-" + string(COPY_YEAR);
  static constexpr int copySymSize = 22;

  SDL_FPoint iconTextVec = measureTextEx(W_NAME, iconTextSize);
  double iconTextX = (get_w() - iconTextVec.x) / 2.0f;
  double iconTextY = (get_h() - iconTextVec.y) / 2.0f + 2;

  drawTextEx(W_NAME, iconTextX, iconTextY, icon_col, 255, iconTextSize);

  double copySymWidth = measureTextEx(copySym, copySymSize).x;
  double copyWidth = measureTextEx(copy).x;
  double copyHeight = measureTextEx(copy).y;
  double licenseWidth = measureTextEx(ctr.text.getString("INFO_BOX_LICENSE_GPL3")).x;

  drawTextEx(ctr.text.getString("INFO_BOX_BUILD_DATE") + " " + string(BUILD_DATE),
             infoSideMargin / 2.0f + borderMargin, infoTopMargin / 2.0f + info_height - borderMargin - 20,
             ctr.text_col);

  auto versionString = ctr.text.getString("INFO_BOX_VER") + " " + string(W_VER);
#if !defined(TARGET_REL)
  versionString += " - " + string(COMMIT_HASH);
#endif

  drawTextEx(versionString, infoSideMargin / 2.0f + borderMargin,
             infoTopMargin / 2.0f + info_height + copyHeight - borderMargin - 20, ctr.text_col);

  drawTextEx(copySym, infoSideMargin / 2.0f + info_width - borderMargin - copySymWidth - copyWidth,
             infoTopMargin / 2.0f + info_height - borderMargin - 20, ctr.text_col, 255, copySymSize);
  drawTextEx(copy, infoSideMargin / 2.0f + info_width - borderMargin - copyWidth,
             infoTopMargin / 2.0f + info_height - borderMargin - 20, ctr.text_col);
  drawTextEx(ctr.text.getString("INFO_BOX_LICENSE_GPL3"),
             infoSideMargin / 2.0f + info_width - borderMargin - licenseWidth,
             infoTopMargin / 2.0f + info_height + copyHeight - borderMargin - 20, ctr.text_col);
}
