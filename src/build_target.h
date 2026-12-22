#if defined(TARGET_REL)
  #define NO_DEBUG
#endif

#include <SDL3/SDL.h>

#if defined(TARGET_WIN)
extern "C" {
  #include "../dpd/mupdf/include/mupdf/fitz.h"
}
  #define _USE_MATH_DEFINES
#else
  #include <mupdf/fitz.h>
#endif
