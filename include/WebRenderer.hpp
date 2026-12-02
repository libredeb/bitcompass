#pragma once

#include <GLES2/gl2.h>

namespace bitcompass {

class WebRenderer {
public:
    WebRenderer(int screen_width, int screen_height);
    ~WebRenderer();

    WebRenderer(const WebRenderer&) = delete;
    WebRenderer& operator=(const WebRenderer&) = delete;

    bool init();
    void shutdown();

    void drawTexture(GLuint texture_id, int top_offset_px) const;

private:
    GLuint compileShader(GLenum type, const char* source) const;

    int screen_width_;
    int screen_height_;
    GLuint program_ = 0;
    GLuint vbo_ = 0;
    GLint a_pos_loc_ = -1;
    GLint a_uv_loc_ = -1;
    GLint u_tex_loc_ = -1;
};

}  // namespace bitcompass