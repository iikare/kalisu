#include "misc.h"

#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <iomanip>

#include "log.h"
#include "wrap.h"

using std::hex;
using std::min;
using std::stringstream;
using std::to_string;

rect pointToRect(const point& a, const point& b) {
  rect result = {0, 0, 0, 0};

  result.x = a.x - 2;
  result.y = min(a.y, b.y) - 4;
  result.width = b.x - a.x + 4;
  result.height = abs(b.y - a.y) + 8;

  return result;
}

point getMousePosition() {
  if (SDL_GetMouseFocus() != nullptr) {
    float x = 0;
    float y = 0;
    SDL_GetMouseState(&x, &y);
    return point(x, y);
  }
  return {-1, -1};
}

void drawTextEx(const string& msg, const SDL_FPoint& pos, const colorRGB& col, unsigned char alpha, int size,
                const string& font) {
  drawTextEx(msg, pos.x, pos.y, col, alpha, size, font);
}
void drawTextEx(const string& msg, int x, int y, const colorRGB& col, unsigned char alpha, int size,
                const string& font) {
  ctr.get_font(font, size).draw(ctr.get_renderer(), msg, x, y, col, alpha);
}

string getExtension(const string& path, bool len4) {
  unsigned long len = len4 ? 4 : 3;
  string p = path;
  transform(p.begin(), p.end(), p.begin(), ::tolower);
  return p.length() > len ? p.substr(p.size() - len) : p;
}

string getDirectory(const string& path) {
  string dir = path;
  // SDL's windows dialog only takes a path ending in a separator as a directory
  return dir.substr(0, dir.find_last_of("/\\") + 1);
}

bool isValidPath(const string& path) {
#if !defined(TARGET_WIN)
  struct stat info;
  // file doesn't exist in filesystem
  if (stat(path.c_str(), &info) == -1) {
    return false;
  }
#endif

  string ext = getExtension(path);

  return isValidExtension(ext);
}

bool isValidExtension(const string& ext) { return ext == "pdf"; }

string toHex(int dec) {
  stringstream stream;
  stream << hex << dec;
  return stream.str();
}

const SDL_FPoint measureTextEx(const string& msg, int size, const string& font) {
  return ctr.get_font(font, size).measure(msg);
}
