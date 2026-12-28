// =============================================================================
//  Shader.h  -  GLSL program wrapper: loads vertex + fragment shader files,
//  resolves  #include "file.glsl"  lines, compiles, links, sets uniforms.
// =============================================================================
#pragma once
#include <string>
#include <unordered_map>
#include "gfx/GL.h"
#include "math/MathLib.h"

class Shader {
public:
    ~Shader();
    // Returns false on compile/link errors (the previous program is kept).
    // define: a name that is #defined in the fragment shader, for variants of the same file.
    bool load(const std::string& vertexPath, const std::string& fragmentPath, const char* define = "");
    bool reload() { return load(m_vertexPath, m_fragmentPath, m_define.c_str()); }
    void use() const { glUseProgram(m_program); }
    GLuint id() const { return m_program; }

    GLint location(const char* name);
    void setInt(const char* name, int v)              { glUniform1i(location(name), v); }
    void setFloat(const char* name, float v)          { glUniform1f(location(name), v); }
    void setVec2(const char* name, float x, float y)  { glUniform2f(location(name), x, y); }
    void setVec3(const char* name, const vec3& v)     { glUniform3f(location(name), v.x, v.y, v.z); }
    void setVec4(const char* name, const vec4& v)     { glUniform4f(location(name), v.x, v.y, v.z, v.w); }
    void setMat3(const char* name, const mat3& m)     { glUniformMatrix3fv(location(name), 1, GL_FALSE, m.ptr()); }
    void setMat4(const char* name, const mat4& m)     { glUniformMatrix4fv(location(name), 1, GL_FALSE, m.ptr()); }

private:
    GLuint m_program = 0;
    std::string m_vertexPath, m_fragmentPath, m_define;
    std::unordered_map<std::string, GLint> m_locations;
};
