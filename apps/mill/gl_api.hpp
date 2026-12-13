#pragma once

#define SDL_MAIN_HANDLED
#include <SDL.h>
#define GL_GLEXT_PROTOTYPES 1
#include <SDL_opengl.h>

#include <stdexcept>
#include <string>

namespace voxics::millgame::graphics {
// Resolve against the current SDL context. The executable remains usable
// without a GL driver, including on Windows with only system OpenGL 1.1.
struct Api {
    template<class Fn>
    static Fn entry(const char* name) {
        auto proc=SDL_GL_GetProcAddress(name);
        if(!proc) throw std::runtime_error(std::string("missing OpenGL procedure ")+name);
        return reinterpret_cast<Fn>(proc);
    }
#define MILL_GL(name) decltype(&::gl##name) name=entry<decltype(&::gl##name)>("gl" #name)
    MILL_GL(GetString);
    MILL_GL(GetError);
    MILL_GL(Enable);
    MILL_GL(Disable);
    MILL_GL(DepthFunc);
    MILL_GL(BlendFunc);
    MILL_GL(Clear);
    MILL_GL(Viewport);
    MILL_GL(GenVertexArrays);
    MILL_GL(BindVertexArray);
    MILL_GL(DeleteVertexArrays);
    MILL_GL(GenBuffers);
    MILL_GL(BindBuffer);
    MILL_GL(BufferData);
    MILL_GL(GetBufferSubData);
    MILL_GL(DeleteBuffers);
    MILL_GL(EnableVertexAttribArray);
    MILL_GL(VertexAttribPointer);
    MILL_GL(VertexAttribIPointer);
    MILL_GL(VertexAttribDivisor);
    MILL_GL(DrawArraysInstanced);
    MILL_GL(DrawArrays);
    MILL_GL(CreateProgram);
    MILL_GL(CreateShader);
    MILL_GL(ShaderSource);
    MILL_GL(CompileShader);
    MILL_GL(GetShaderiv);
    MILL_GL(GetShaderInfoLog);
    MILL_GL(AttachShader);
    MILL_GL(DeleteShader);
    MILL_GL(LinkProgram);
    MILL_GL(GetProgramiv);
    MILL_GL(GetProgramInfoLog);
    MILL_GL(UseProgram);
    MILL_GL(GetUniformLocation);
    MILL_GL(Uniform1i);
    MILL_GL(Uniform1f);
    MILL_GL(Uniform2f);
    MILL_GL(Uniform3f);
    MILL_GL(Uniform3fv);
    MILL_GL(UniformMatrix3fv);
    MILL_GL(ActiveTexture);
    MILL_GL(GenTextures);
    MILL_GL(BindTexture);
    MILL_GL(TexParameteri);
    MILL_GL(TexImage2D);
    MILL_GL(TexImage3D);
    MILL_GL(TexSubImage2D);
    MILL_GL(GenerateMipmap);
    MILL_GL(GenFramebuffers);
    MILL_GL(BindFramebuffer);
    MILL_GL(FramebufferTexture2D);
    MILL_GL(DrawBuffer);
    MILL_GL(ReadBuffer);
    MILL_GL(CheckFramebufferStatus);
    MILL_GL(ReadPixels);
    MILL_GL(Finish);
#undef MILL_GL
};
} // namespace voxics::millgame::graphics
