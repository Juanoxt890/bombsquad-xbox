#pragma once

#include <string>
#include <vector>
#include <deque>
#include <mutex>

#define GL_GLEXT_PROTOTYPES 1
#include <GLES2/gl2.h>

namespace BombSquad {

class XboxConsoleRenderer {
public:
    static XboxConsoleRenderer& Instance();

    void InitGL();
    void AddLogLine(const std::string& line);
    void SetHalted(bool halted, const std::string& errorMsg = "");
    bool IsHalted() const { std::lock_guard<std::mutex> lock(m_mutex); return m_halted; }
    std::string GetHaltMessage() const { std::lock_guard<std::mutex> lock(m_mutex); return m_haltError; }
    void Render(float screenAspect, float timeSec);
    void Cleanup();

private:
    XboxConsoleRenderer();
    ~XboxConsoleRenderer();

    void UploadFontTexture();
    void DrawChar(float x, float y, float w, float h, char c, float r, float g, float b, std::vector<float>& vertices);
    void DrawString(float x, float y, float charW, float charH, const std::string& text, float r, float g, float b, std::vector<float>& vertices);

    GLuint m_fontTexture{0};
    GLuint m_program{0};
    GLint  m_posAttrib{-1};
    GLint  m_texAttrib{-1};
    GLint  m_colAttrib{-1};
    GLuint m_vbo{0};

    bool m_initialized{false};
    bool m_halted{false};
    std::string m_haltError;

    std::deque<std::string> m_logLines;
    mutable std::mutex m_mutex;
};

} // namespace BombSquad
