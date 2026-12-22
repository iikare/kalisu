#pragma once

#include <mutex>
#include <string>

#include "build_target.h"

using std::string;

class ioController {
 public:
  ioController() = delete;
  ioController(const char* name, const char* pattern) : filter{name, pattern} {}

  void dialog(SDL_Window* window);
  // takes over the path once an open dialog is answered
  void update();
  void reset();
  void resetPending();
  void setPending(string path);

  bool pending() const { return pending_item; }
  string getPath() const { return path; }

 private:
  // can be called from another thread
  static void SDLCALL on_result(void* userdata, const char* const* files, int filter);

  SDL_DialogFileFilter filter;

  bool pending_item = false;
  string path;
  string working_dir;

  std::mutex lock;
  bool dialog_open = false;
  bool answered = false;
  string result;
  string error;
};
