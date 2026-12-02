#include "WebRenderer.hpp"

#include <algorithm>
#include <iostream>
#include <string>

namespace bitcompass {

namespace {

constexpr const char* kVertexShaderSrc = R"(
attribute vec2 a_pos;
attribute vec2 a_uv;
varying vec2 v_uv;
void main() {
    v_uv = a_uv;
    gl_Position = vec4(a_pos, 0.0, 1.0);
}
)";

constexpr const char* kFragmentShaderSrc = R"(
precision mediump float;
varying vec2 v_uv;
uniform sampler2D u_tex;
void main() {
    gl_FragColor = texture2D(u_tex, v_uv);
}
)";

}  // namespace

WebRenderer::WebRenderer(int screen_width, int screen_height)
    : screen_width_(screen_width), screen_height_(screen_height) {}

WebRenderer::~WebRenderer() {
    shutdown();
}

GLuint WebRenderer::compileShader(GLenum type, const char* source) const {
    GLuint shader = glCreateShader(type);
    if (shader == 0) {
        return 0;
    }
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        GLint log_len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &log_len);
        std::string log(static_cast<std::size_t>(std::max(1, log_len)), '\0');
        glGetShaderInfoLog(shader, log_len, nullptr, log.data());
        std::cerr << "[WebRenderer] Shader compile error: " << log << "\n";
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool WebRenderer::init() {
    GLuint vs = compileShader(GL_VERTEX_SHADER, kVertexShaderSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, kFragmentShaderSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }

    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint log_len = 0;
        glGetProgramiv(program_, GL_INFO_LOG_LENGTH, &log_len);
        std::string log(static_cast<std::size_t>(std::max(1, log_len)), '\0');
        glGetProgramInfoLog(program_, log_len, nullptr, log.data());
        std::cerr << "[WebRenderer] Program link error: " << log << "\n";
        shutdown();
        return false;
    }

    a_pos_loc_ = glGetAttribLocation(program_, "a_pos");
    a_uv_loc_ = glGetAttribLocation(program_, "a_uv");
    u_tex_loc_ = glGetUniformLocation(program_, "u_tex");

    glGenBuffers(1, &vbo_);
    return vbo_ != 0;
}

void WebRenderer::shutdown() {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
}

void WebRenderer::drawTexture(GLuint texture_id, int top_offset_px) const {
    if (program_ == 0 || vbo_ == 0 || texture_id == 0 || screen_height_ <= 0) {
        return;
    }

    const int clamped_top = std::clamp(top_offset_px, 0, screen_height_);
    const float ndc_top = 1.0f - (2.0f * static_cast<float>(clamped_top)) /
                                  static_cast<float>(screen_height_);
    const float ndc_bottom = -1.0f;

    // Interleaved [x_ndc, y_ndc, u, v] for a full-width quad below top_offset_px
    const float verts[] = {
        -1.0f, ndc_top,    0.0f, 0.0f,
         1.0f, ndc_top,    1.0f, 0.0f,
        -1.0f, ndc_bottom, 0.0f, 1.0f,
         1.0f, ndc_bottom, 1.0f, 1.0f,
    };

    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(program_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_DYNAMIC_DRAW);

    const GLsizei stride = 4 * static_cast<GLsizei>(sizeof(float));
    glEnableVertexAttribArray(static_cast<GLuint>(a_pos_loc_));
    glVertexAttribPointer(
        static_cast<GLuint>(a_pos_loc_),
        2,
        GL_FLOAT,
        GL_FALSE,
        stride,
        nullptr);

    glEnableVertexAttribArray(static_cast<GLuint>(a_uv_loc_));
    glVertexAttribPointer(
        static_cast<GLuint>(a_uv_loc_),
        2,
        GL_FLOAT,
        GL_FALSE,
        stride,
        reinterpret_cast<const void*>(2 * sizeof(float)));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_id);
    glUniform1i(u_tex_loc_, 0);

    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glBindTexture(GL_TEXTURE_2D, 0);
    glDisableVertexAttribArray(static_cast<GLuint>(a_pos_loc_));
    glDisableVertexAttribArray(static_cast<GLuint>(a_uv_loc_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
}

}  // namespace bitcompass