#include "pk/gl.h"

#include <SDL.h>

#define PK_GL_DEFINE(name, type) type name = nullptr;
PK_GL_FUNCTIONS(PK_GL_DEFINE)
#undef PK_GL_DEFINE

namespace pk {

bool gl_desktop = false;

const char* load_gl() {
    const char* missing = nullptr;
#define PK_GL_LOAD(name, type)                                              \
    name = reinterpret_cast<type>(SDL_GL_GetProcAddress(#name));            \
    if (!name && !missing) missing = #name;
    PK_GL_FUNCTIONS(PK_GL_LOAD)
#undef PK_GL_LOAD
    return missing;
}

const char* glsl_header() {
    return gl_desktop ? "#version 330 core\n" : "#version 300 es\nprecision mediump float;\n";
}

}  // namespace pk
