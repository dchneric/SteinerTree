// A linked GLSL program with cached uniform locations.
#pragma once

#include "gl/GLApi.h"

#include <string>
#include <unordered_map>

class Program {
public:
    bool Build(const char* vertexSrc, const char* fragmentSrc, const char* name, std::string& error);
    void Use() const { glUseProgram(id_); }

    void SetInt(const char* n, int v) { glUniform1i(Loc(n), v); }
    void SetFloat(const char* n, float v) { glUniform1f(Loc(n), v); }
    void SetVec2(const char* n, float x, float y) { glUniform2f(Loc(n), x, y); }
    void SetVec3(const char* n, float x, float y, float z) { glUniform3f(Loc(n), x, y, z); }
    void SetVec3Array(const char* n, const float* v, int count) { glUniform3fv(Loc(n), count, v); }
    void SetVec4Array(const char* n, const float* v, int count) { glUniform4fv(Loc(n), count, v); }
    void SetMat4(const char* n, const float* m) { glUniformMatrix4fv(Loc(n), 1, GL_FALSE, m); }
    GLint Loc(const char* name);

private:
    GLuint id_ = 0;
    std::unordered_map<std::string, GLint> locs_;
};
