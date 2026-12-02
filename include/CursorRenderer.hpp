#pragma once

#include <GLES2/gl2.h>

namespace bitcompass {

class CursorRenderer {
public:
    CursorRenderer(int screen_width, int screen_height);
    ~CursorRenderer();

    CursorRenderer(const CursorRenderer&) = delete;
    CursorRenderer& operator=(const CursorRenderer&) = delete;

    bool init();
    void shutdown();

    void draw(float x, float y, bool click_pulse, float scroll_delta_y) const;

private:
    GLuint compileShader(GLenum type, const char* source) const;

    int screen_width_;
    int screen_height_;
    GLuint program_ = 0;
    GLuint vbo_ = 0;
    GLint u_mvp_loc_ = -1;
    GLint u_color_loc_ = -1;
    GLint a_pos_loc_ = -1;
};

}  // namespace bitcompass