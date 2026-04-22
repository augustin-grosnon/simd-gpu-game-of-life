#include "Shader.hpp"
#include <vector>
#include <stdexcept>

using gol::graphics::Shader;

static std::string getShaderInfoLog(GLuint shader)
{
    GLint len = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
    if (len <= 0) return std::string();
    std::vector<char> buf(static_cast<size_t>(len) + 1);
    glGetShaderInfoLog(shader, len, nullptr, buf.data());
    return std::string(buf.data());
}

static std::string getProgramInfoLog(GLuint program)
{
    GLint len = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &len);
    if (len <= 0) return std::string();
    std::vector<char> buf(static_cast<size_t>(len) + 1);
    glGetProgramInfoLog(program, len, nullptr, buf.data());
    return std::string(buf.data());
}

GLuint Shader::compile(GLenum type, const std::string &src)
{
    GLuint shader = glCreateShader(type);
    const char *cstr = src.c_str();
    glShaderSource(shader, 1, &cstr, nullptr);
    glCompileShader(shader);

    GLint status = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == GL_TRUE) return shader;

    std::string log = getShaderInfoLog(shader);
    glDeleteShader(shader);
    throw std::runtime_error(log.empty() ? "shader compile failed" : log);
}

bool Shader::create(const std::string &vsSrc, const std::string &fsSrc)
{
    GLuint vs = 0;
    GLuint fs = 0;
    GLuint program = 0;

    try {
        vs = compile(GL_VERTEX_SHADER, vsSrc);
        fs = compile(GL_FRAGMENT_SHADER, fsSrc);

        program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);

        GLint linkStatus = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &linkStatus);
        if (linkStatus != GL_TRUE) {
            std::string log = getProgramInfoLog(program);
            glDeleteProgram(program);
            glDeleteShader(vs);
            glDeleteShader(fs);
            (void)log;
            return false;
        }

        glDeleteShader(vs);
        glDeleteShader(fs);

        _id = program;
        return true;
    } catch (...) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        if (program) glDeleteProgram(program);
        return false;
    }
}

void Shader::use() const
{
    if (_id) glUseProgram(_id);
}

GLuint Shader::id() const
{
    return _id;
}

void Shader::destroy()
{
    if (_id) {
        glDeleteProgram(_id);
        _id = 0;
    }
}
