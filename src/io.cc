#include "io.h"

#include "misc.h"

void ioController::dialog(SDL_Window* window) {
  {
    std::lock_guard<std::mutex> guard(lock);
    if (dialog_open) {
      return;
    }
    dialog_open = true;
  }

  if (working_dir.empty()) {
    char* cwd = SDL_GetCurrentDirectory();
    working_dir = cwd == nullptr ? "" : cwd;
    SDL_free(cwd);
  }
  SDL_ShowOpenFileDialog(on_result, this, window, &filter, 1,
                         working_dir.empty() ? nullptr : working_dir.c_str(), false);
}

void SDLCALL ioController::on_result(void* userdata, const char* const* files, int) {
  ioController* self = static_cast<ioController*>(userdata);
  std::lock_guard<std::mutex> guard(self->lock);

  // null list is an error, empty list is a cancelled dialog
  self->error = files == nullptr ? SDL_GetError() : "";
  self->result = files != nullptr && files[0] != nullptr ? files[0] : "";
  self->answered = true;
}

void ioController::update() {
  std::lock_guard<std::mutex> guard(lock);
  if (!answered) {
    return;
  }
  answered = false;
  dialog_open = false;

  if (!error.empty()) {
    logW(LL_WARN, "unable to open file dialog:", error);
  }
  if (!result.empty()) {
    working_dir = getDirectory(result);
    setPending(result);
  }
}

void ioController::reset() {
  path = "";
  pending_item = false;
}

void ioController::resetPending() { pending_item = false; }

void ioController::setPending(string path) {
  this->path = path;
  pending_item = true;
}
