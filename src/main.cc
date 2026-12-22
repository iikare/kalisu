#include <SDL3/SDL_main.h>

#include "aghfile.h"
#include "build_target.h"
#include "controller.h"
#include "log.h"
#include "misc.h"
#include "wrap.h"

controller ctr;

using std::max;
using std::min;

int main(int argc, char* argv[]) {
  if (!ctr.init(assetSet)) {
    ctr.close();
    return 1;
  }
  if (argc >= 2) {
    ctr.open_file.setPending(argv[1]);
  }

  float y_off = 0;
  float scr_spd = 30;
  bool show_info = false;

  while (ctr.run()) {
    float wheel = ctr.wheel_move();
    if (wheel != 0) {
      y_off += wheel * scr_spd;
    }
    if (isKeyDown(SDL_SCANCODE_DOWN)) {
      y_off -= scr_spd * 0.1f;
    }
    if (isKeyDown(SDL_SCANCODE_UP)) {
      y_off += scr_spd * 0.1f;
    }
    if ((isKeyDown(SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL) && isKeyPressed(SDL_SCANCODE_O)) ||
        (ctr.left_click() && !ctr.loaded())) {
      ctr.open_dialog();
    }
    if (isKeyDown(SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL)) {
      // close document
      if (isKeyPressed(SDL_SCANCODE_W)) {
        if (ctr.loaded()) {
          ctr.unload();
          ctr.update_title();
          show_info = false;
        }
        else {
          ctr.set_close();
        }
      }
      if (isKeyPressed(SDL_SCANCODE_I)) {
        show_info = !show_info;
      }
    }

    if (isKeyPressed(SDL_SCANCODE_SPACE, SDL_SCANCODE_PAGEDOWN, SDL_SCANCODE_W)) {
      float last_bp_abs_y = 0.0f;
      float current_page_abs_y = 0.0f;
      bool snap = false;

      for (unsigned int p = 0; p < ctr.pages.size(); p++) {
        const auto& tex = ctr.pages[p];
        float scale = (float)ctr.get_w() / (float)tex.width;

        for (auto& l : ctr.breakpoints[p]) {
          float bp_abs_y = current_page_abs_y + (l * scale);

          if (bp_abs_y + y_off > (float)ctr.get_h() + 1.0f) {
            // always ignore padded last breakpoint on page
            if (l == ctr.breakpoints[p].front() && p) {
              y_off = -bp_abs_y;
            }
            else {
              y_off = -last_bp_abs_y;
            }
            snap = true;
            break;
          }
          last_bp_abs_y = bp_abs_y;
        }
        if (snap) {
          break;
        }
        current_page_abs_y += (float)tex.height * scale;
      }
    }
    else if (isKeyPressed(SDL_SCANCODE_PAGEUP, SDL_SCANCODE_B)) {
      float current_page_abs_y = 0.0f;
      float target_y = 0.0f;
      bool found_any_above = false;
      bool finished = false;

      for (unsigned int p = 0; p < ctr.pages.size(); p++) {
        const auto& tex = ctr.pages[p];
        float scale = (float)ctr.get_w() / (float)tex.width;

        for (auto& l : ctr.breakpoints[p]) {
          // always ignore padded last breakpoint on page
          if (l == ctr.breakpoints[p].back()) {
            continue;
          }
          float bp_abs_y = current_page_abs_y + (l * scale);

          if (bp_abs_y < -y_off - 1.0f) {
            target_y = bp_abs_y;
            found_any_above = true;
          }
          else {
            finished = true;
            break;
          }
        }

        if (finished) {
          break;
        }
        current_page_abs_y += (float)tex.height * scale;
      }

      y_off = found_any_above ? -target_y : 0.0f;
    }

    SDL_Scancode k = ctr.first_key_pressed();
    if (k != SDL_SCANCODE_UNKNOWN && k != SDL_SCANCODE_I) {
      show_info = false;
    }

    if (isKeyPressed(SDL_SCANCODE_HOME) || y_off > 0 ||
        (!isKeyDown(SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT) && isKeyPressed(SDL_SCANCODE_G))) {
      y_off = 0;
    }
    if (ctr.get_total_height() > ctr.get_h()) {
      float min_y = -(ctr.get_total_height() - ctr.get_h());
      if (isKeyPressed(SDL_SCANCODE_END) ||
          (isKeyDown(SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT) && isKeyPressed(SDL_SCANCODE_G))) {
        y_off = min(y_off, min_y);
      }
      else {
        y_off = max(y_off, min_y);
      }
    }
    else {
      y_off = 0;
    }

    ctr.begin();

    float current_y = y_off;
    int last_bp_y = current_y;
    bool breakpoint_render = true;
    for (unsigned int p = 0; p < ctr.pages.size(); p++) {
      const auto& tex = ctr.pages[p];
      float scale = ctr.get_w() / (float)tex.width;
      float page_h = (float)tex.height * scale;

      if (current_y + page_h > 0 && current_y < ctr.get_h()) {
        ctr.draw_page(p, current_y);
      }
      else if (current_y + page_h < -(float)ctr.get_h() || current_y > 2.0f * ctr.get_h()) {
        // a page over a window height away is rendered again when needed
        ctr.release_page(p);
      }

      //// debug
      // for (const auto& l : ctr.systems[p]) {
      // if (current_y + l.first * scale > 0 && current_y + l.first * scale < ctr.get_h()) {
      // drawLine(0, current_y + l.first * scale, ctr.get_w(), current_y + l.first * scale, ctr.icon_col);
      //}
      // if (current_y + l.second * scale > 0 && current_y + l.second * scale < ctr.get_h()) {
      // drawLine(0, current_y + l.second * scale, ctr.get_w(), current_y + l.second * scale, ctr.icon_col);
      //}
      //}
      for (unsigned int li = 0; li < ctr.breakpoints[p].size(); ++li) {
        int l = ctr.breakpoints[p][li];
        if (current_y + l * scale >= 0 && current_y + l * scale < ctr.get_h()) {
          if (breakpoint_render) {
            // breakpoint_render = false;
            float tipX = ctr.get_w() * 12.0f / W_WIDTH + 6.0f;
            float tipY = current_y + l * scale;
            drawLineEx(0, tipY, tipX - 1, tipY, 2, ctr.text_col);
            drawTriangle({tipX, tipY}, {tipX - 6, tipY - 5}, {tipX - 6, tipY + 5}, ctr.text_col);
          }
        }

        int current_bp_y = current_y + l * scale;

        if (current_bp_y > (int)ctr.get_h() && last_bp_y <= (int)ctr.get_h()) {
          if (current_y < ctr.get_h()) {
            ctr.render_hatch(last_bp_y, current_bp_y - last_bp_y, ctr.get_w() * 10.0 / W_WIDTH);

            break;
          }
        }

        last_bp_y = current_bp_y;
      }

      current_y += page_h;
    }

    if (!ctr.loaded() || ctr.open_file.pending()) {
      string load_text = ctr.open_file.pending() ? "loading..." : "load a pdf w/ctrl-o";
      int load_text_size = 30;
      SDL_FPoint load_text_bounds = measureTextEx(load_text, load_text_size);
      drawTextEx(load_text, ctr.get_w() / 2.0f - load_text_bounds.x / 2.0f,
                 ctr.get_h() / 2.0f - load_text_bounds.y / 20, ctr.text_col, 255, load_text_size);

      if (!ctr.loaded()) {
        string info_text = "info - ctrl-i";
        int info_text_size = 18;
        SDL_FPoint info_text_bounds = measureTextEx(info_text, info_text_size);
        drawTextEx(info_text, ctr.get_w() / 2.0f - info_text_bounds.x / 2.0f,
                   ctr.get_h() / 2.0f + load_text_bounds.y + 4 - info_text_bounds.y / 20, ctr.text_col, 255,
                   info_text_size);
      }
    }

    if (show_info) {
      ctr.render_info();
    }
    ctr.end();

    if (ctr.open_file.pending()) {
      ctr.load(ctr.open_file.getPath());
      ctr.open_file.reset();
      y_off = 0;
    }

    ctr.update();
  }

  ctr.unload();
  ctr.close();
  return 0;
}
