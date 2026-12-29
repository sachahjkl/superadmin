#pragma once
#include "scene.hpp"
#include <rlgl.h>
#include <stdexcept>

namespace office {

inline Shader compileShader(const char *vert,const char *frag) {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    auto mobile=[](const char *source) {
        if (!source) return string{};
        string_view body(source);
        body.remove_prefix(body.find('\n')+1);
        return string("#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n")+string(body);
    };
    const string vertex=mobile(vert), fragment=mobile(frag);
    return LoadShaderFromMemory(vert ? vertex.c_str() : nullptr,frag ? fragment.c_str() : nullptr);
#else
    return LoadShaderFromMemory(vert,frag);
#endif
}

struct Program {
    Shader shader;
    std::unordered_map<string_view,int> uniforms;
    Program(const char *vert, const char *frag, const char *name) : shader(compileShader(vert,frag)) {
        if (!shader.id || shader.id==rlGetShaderIdDefault())
            throw std::runtime_error(string("Cannot compile the ")+name+" shader. Check the graphics driver.");
    }
    Program(const Program &)=delete;
    ~Program() { UnloadShader(shader); }
    int location(const char *name) {
        auto [it,inserted]=uniforms.try_emplace(name,-1);
        if (inserted) it->second=GetShaderLocation(shader,name);
        return it->second;
    }
    void start() { rlEnableShader(shader.id); }
    void begin() { BeginShaderMode(shader); start(); }
    void set(const char *name,int v) { rlSetUniform(location(name),&v,SHADER_UNIFORM_INT,1); }
    void set(const char *name,float v) { rlSetUniform(location(name),&v,SHADER_UNIFORM_FLOAT,1); }
    void set(const char *name,Vector2 v) { rlSetUniform(location(name),&v,SHADER_UNIFORM_VEC2,1); }
    void set(const char *name,V v) { rlSetUniform(location(name),&v,SHADER_UNIFORM_VEC3,1); }
    void set(const char *name,Matrix m) { rlSetUniformMatrix(location(name),m); }
    void bind(const char *name,Texture texture,int slot) {
        rlActiveTextureSlot(slot);
        rlEnableTexture(texture.id);
        set(name,slot);
        rlActiveTextureSlot(0);
    }
    void sample(const char *name,Texture texture) { SetShaderValueTexture(shader,location(name),texture); }
};

} // namespace office
