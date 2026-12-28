#include "gfx/Shader.h"
#include "core/FileUtil.h"
#include <cstdio>
#include <vector>

namespace {

std::string directoryOf(const std::string& path) {
    size_t slash = path.find_last_of("\\/");
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

// Reads a shader file and replaces  #include "x.glsl"  with the file contents.
bool loadSource(const std::string& path, std::string& out, int depth = 0) {
    std::string text;
    if (!readTextFile(path, text)) {
        std::printf("[shader] cannot read '%s'\n", path.c_str());
        return false;
    }
    std::string dir = directoryOf(path);
    out.clear();
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        size_t inc = line.find("#include");
        if (inc != std::string::npos && depth < 4) {
            size_t q1 = line.find('"', inc);
            size_t q2 = (q1 == std::string::npos) ? q1 : line.find('"', q1 + 1);
            if (q1 != std::string::npos && q2 != std::string::npos) {
                std::string included;
                if (!loadSource(dir + line.substr(q1 + 1, q2 - q1 - 1), included, depth + 1)) return false;
                out += included;
                out += "\n";
            }
        } else {
            out += line;
            out += "\n";
        }
        pos = end + 1;
    }
    return true;
}

GLuint compile(GLenum type, const std::string& source, const std::string& name) {
    GLuint shader = glCreateShader(type);
    const GLchar* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log((size_t)(len > 1 ? len : 1));
        glGetShaderInfoLog(shader, (GLsizei)log.size(), nullptr, &log[0]);
        std::printf("[shader] compile error in %s:\n%s\n", name.c_str(), &log[0]);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
} // namespace

Shader::~Shader() {
    if (m_program) glDeleteProgram(m_program);
}

bool Shader::load(const std::string& vertexPath, const std::string& fragmentPath, const char* define) {
    m_vertexPath = vertexPath;
    m_fragmentPath = fragmentPath;
    m_define = define;
    std::string vPath = resolveAssetPath(vertexPath);
    std::string fPath = resolveAssetPath(fragmentPath);

    std::string vSrc, fSrc;
    if (!loadSource(vPath, vSrc) || !loadSource(fPath, fSrc)) return false;
    if (!m_define.empty()) fSrc.insert(fSrc.find('\n') + 1, "#define " + m_define + "\n");   // after the #version line

    GLuint vs = compile(GL_VERTEX_SHADER, vSrc, vertexPath);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fSrc, fragmentPath);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log((size_t)(len > 1 ? len : 1));
        glGetProgramInfoLog(program, (GLsizei)log.size(), nullptr, &log[0]);
        std::printf("[shader] link error (%s + %s):\n%s\n", vertexPath.c_str(), fragmentPath.c_str(), &log[0]);
        glDeleteProgram(program);
        return false;
    }
    if (m_program) glDeleteProgram(m_program);
    m_program = program;
    m_locations.clear();
    std::printf("[shader] loaded %s + %s %s\n", vertexPath.c_str(), fragmentPath.c_str(), define);
    return true;
}

GLint Shader::location(const char* name) {
    std::unordered_map<std::string, GLint>::iterator it = m_locations.find(name);
    if (it != m_locations.end()) return it->second;
    GLint loc = glGetUniformLocation(m_program, name);
    m_locations[name] = loc;
    return loc;
}
