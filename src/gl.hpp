#pragma once

#include <SDL3/SDL.h>
#if BITGUI_GL_TARGET == 30
#include <GLES3/gl3.h>
#else
#include <SDL3/SDL_opengl.h>
#endif

#include <algorithm>
#include <stdexcept>
#include <string>

namespace bitgui {

template<class T>
T glProc(const char* name) {
    auto proc = SDL_GL_GetProcAddress(name);
    if (!proc) throw std::runtime_error(std::string("Missing OpenGL function: ") + name);
    return reinterpret_cast<T>(proc);
}

struct Shaders {
    PFNGLCREATESHADERPROC createShader = glProc<PFNGLCREATESHADERPROC>("glCreateShader");
    PFNGLSHADERSOURCEPROC source = glProc<PFNGLSHADERSOURCEPROC>("glShaderSource");
    PFNGLCOMPILESHADERPROC compile = glProc<PFNGLCOMPILESHADERPROC>("glCompileShader");
    PFNGLGETSHADERIVPROC shaderStatus = glProc<PFNGLGETSHADERIVPROC>("glGetShaderiv");
    PFNGLGETSHADERINFOLOGPROC shaderLog = glProc<PFNGLGETSHADERINFOLOGPROC>("glGetShaderInfoLog");
    PFNGLDELETESHADERPROC deleteShader = glProc<PFNGLDELETESHADERPROC>("glDeleteShader");
    PFNGLCREATEPROGRAMPROC createProgram = glProc<PFNGLCREATEPROGRAMPROC>("glCreateProgram");
    PFNGLATTACHSHADERPROC attach = glProc<PFNGLATTACHSHADERPROC>("glAttachShader");
    PFNGLLINKPROGRAMPROC link = glProc<PFNGLLINKPROGRAMPROC>("glLinkProgram");
    PFNGLGETPROGRAMIVPROC programStatus = glProc<PFNGLGETPROGRAMIVPROC>("glGetProgramiv");
    PFNGLGETPROGRAMINFOLOGPROC programLog = glProc<PFNGLGETPROGRAMINFOLOGPROC>("glGetProgramInfoLog");
    PFNGLDELETEPROGRAMPROC deleteProgram = glProc<PFNGLDELETEPROGRAMPROC>("glDeleteProgram");
    PFNGLUSEPROGRAMPROC use = glProc<PFNGLUSEPROGRAMPROC>("glUseProgram");
    PFNGLGETUNIFORMLOCATIONPROC uniform = glProc<PFNGLGETUNIFORMLOCATIONPROC>("glGetUniformLocation");
    PFNGLUNIFORM2FPROC setVec2 = glProc<PFNGLUNIFORM2FPROC>("glUniform2f");

    PFNGLBINDATTRIBLOCATIONPROC bindAttribute = glProc<PFNGLBINDATTRIBLOCATIONPROC>("glBindAttribLocation");
    PFNGLGENBUFFERSPROC genBuffers = glProc<PFNGLGENBUFFERSPROC>("glGenBuffers");
    PFNGLDELETEBUFFERSPROC deleteBuffers = glProc<PFNGLDELETEBUFFERSPROC>("glDeleteBuffers");
    PFNGLBINDBUFFERPROC bindBuffer = glProc<PFNGLBINDBUFFERPROC>("glBindBuffer");
    PFNGLBUFFERDATAPROC bufferData = glProc<PFNGLBUFFERDATAPROC>("glBufferData");
    PFNGLVERTEXATTRIBPOINTERPROC attribute = glProc<PFNGLVERTEXATTRIBPOINTERPROC>("glVertexAttribPointer");
    PFNGLENABLEVERTEXATTRIBARRAYPROC enableAttribute = glProc<PFNGLENABLEVERTEXATTRIBARRAYPROC>("glEnableVertexAttribArray");
    PFNGLDISABLEVERTEXATTRIBARRAYPROC disableAttribute = glProc<PFNGLDISABLEVERTEXATTRIBARRAYPROC>("glDisableVertexAttribArray");

    GLuint stage(GLenum type, const char* code) const {
        const GLuint shader = createShader(type);
        source(shader, 1, &code, nullptr);
        compile(shader);
        GLint ok, size;
        shaderStatus(shader, GL_COMPILE_STATUS, &ok);
        if (ok) return shader;
        shaderStatus(shader, GL_INFO_LOG_LENGTH, &size);
        std::string log(std::max(1, size), '\0');
        shaderLog(shader, size, nullptr, log.data());
        deleteShader(shader);
        throw std::runtime_error(log.c_str());
    }

};

} // namespace bitgui
