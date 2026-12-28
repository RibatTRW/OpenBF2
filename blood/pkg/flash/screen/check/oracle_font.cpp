// C++ SwiffFont oracle half: real SwiffFont.cpp with the FontRenderer seam forwards.
#ifndef F6PROBE_STUB_H
#define F6PROBE_STUB_H
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
static inline unsigned long GetEnvironmentVariableA(const char* n, char*, unsigned long){ return 0; }
#define _TRUNCATE ((size_t)-1)
static inline int _snprintf_s(char* buf, size_t n, size_t, const char* fmt, ...) {
    va_list ap; va_start(ap, fmt); int r = vsnprintf(buf, n, fmt, ap); va_end(ap); return r;
}
#endif
#define BF2_IMAGE_RENDDX9 1
#include "Code/BF2/GeomMisc/FontSystem/SwiffFont.cpp"

extern "C" void* oracle_new_font_renderer() { return new dice::hfe::geom::FontRenderer(); }
extern "C" void* oracle_new_font_system() { return dice::hfe::geom::createFontSystem(80045u, 0); }
