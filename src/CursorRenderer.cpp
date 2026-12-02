#include "CursorRenderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>

namespace bitcompass {

namespace {

constexpr const char* kVertexShaderSrc = R"(
attribute vec2 a_pos;
uniform mat4 u_mvp;
void main() {
    gl_Position = u_mvp * vec4(a_pos, 0.0, 1.0);
}
)";

constexpr const char* kFragmentShaderSrc = R"(
precision mediump float;
uniform vec4 u_color;
void main() {
    gl_FragColor = u_color;
}
)";

// Build an orthographic projection matrix mapping [0..width] x [0..height] (top-left origin)
std::array<float, 16> makeOrtho(float w, float h) {
    const float left = 0.0f;
    const float right = w;
    const float bottom = h;
    const float top = 0.0f;
    const float near_z = -1.0f;
    const float far_z = 1.0f;

    std::array<float, 16> m{};
    m[0] = 2.0f / (right - left);
    m[5] = 2.0f / (top - bottom);
    m[10] = -2.0f / (far_z - near_z);
    m[12] = -(right + left) / (right - left);
    m[13] = -(top + bottom) / (top - bottom);
    m[14] = -(far_z + near_z) / (far_z - near_z);
    m[15] = 1.0f;
    return m;
}

std::array<float, 16> translate2D(const std::array<float, 16>& ortho, float tx, float ty) {
    std::array<float, 16> out = ortho;
    out[12] = ortho[0] * tx + ortho[4] * ty + ortho[12];
    out[13] = ortho[1] * tx + ortho[5] * ty + ortho[13];
    return out;
}

}  // namespace

CursorRenderer::CursorRenderer(int screen_width, int screen_height)
    : screen_width_(screen_width), screen_height_(screen_height) {}

CursorRenderer::~CursorRenderer() {
    shutdown();
}

GLuint CursorRenderer::compileShader(GLenum type, const char* source) const {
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
        std::cerr << "[CursorRenderer] Shader compile error: " << log << "\n";
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool CursorRenderer::init() {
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
        std::cerr << "[CursorRenderer] Program link error: " << log << "\n";
        shutdown();
        return false;
    }

    a_pos_loc_ = glGetAttribLocation(program_, "a_pos");
    u_mvp_loc_ = glGetUniformLocation(program_, "u_mvp");
    u_color_loc_ = glGetUniformLocation(program_, "u_color");

    // Pointer arrow vertices in local pixel coordinates (tip at 0,0)
    // Dark outline polygon + bright foreground arrow
    constexpr float kArrowVerts[] = {
        // Outline (slightly larger)
        -2.0f, -3.0f,
        -2.0f,  23.0f,
         5.0f,  17.0f,
         9.0f,  26.0f,
        14.0f,  24.0f,
        10.0f,  15.0f,
        18.0f,  15.0f,

        // Inner pointer fill
         0.0f,   0.0f,
         0.0f,  19.0f,
         5.5f,  14.2f,
         9.5f,  23.0f,
        12.2f,  21.8f,
         8.2f,  13.2f,
        14.5f,  13.2f,
    };

    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kArrowVerts), kArrowVerts, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    return true;
}

void CursorRenderer::shutdown() {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
}

void CursorRenderer::draw(float x, float y, bool click_pulse, float scroll_delta_y) const {
    if (program_ == 0 || vbo_ == 0) {
        return;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(program_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    glEnableVertexAttribArray(static_cast<GLuint>(a_pos_loc_));
    glVertexAttribPointer(
        static_cast<GLuint>(a_pos_loc_),
        2,
        GL_FLOAT,
        GL_FALSE,
        2 * sizeof(float),
        nullptr);

    const auto ortho = makeOrtho(
        static_cast<float>(screen_width_),
        static_cast<float>(screen_height_));
    const auto mvp = translate2D(ortho, x, y);
    glUniformMatrix4fv(u_mvp_loc_, 1, GL_FALSE, mvp.data());

    // Draw dark outline
    glUniform4f(u_color_loc_, 0.05f, 0.05f, 0.07f, 0.92f);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 7);

    // Draw pointer fill (amber/cyan highlight on click or active scroll)
    if (click_pulse) {
        glUniform4f(u_color_loc_, 1.0f, 0.78f, 0.15f, 1.0f);
    } else if (std::abs(scroll_delta_y) > 0.01f) {
        glUniform4f(u_color_loc_, 0.25f, 0.85f, 1.0f, 1.0f);
    } else {
        glUniform4f(u_color_loc_, 0.98f, 0.98f, 1.0f, 1.0f);
    }
    glDrawArrays(GL_TRIANGLE_FAN, 7, 7);

    glDisableVertexAttribArray(static_cast<GLuint>(a_pos_loc_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
    glDisable(GL_BLEND);
}

}  // namespace bitcompass