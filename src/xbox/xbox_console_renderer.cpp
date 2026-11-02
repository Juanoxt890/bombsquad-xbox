#include "xbox_console_renderer.h"
#include "font8x8_basic.h"
#include <cmath>
#include <algorithm>

namespace BombSquad {

XboxConsoleRenderer& XboxConsoleRenderer::Instance() {
    static XboxConsoleRenderer s_instance;
    return s_instance;
}

XboxConsoleRenderer::XboxConsoleRenderer() = default;
XboxConsoleRenderer::~XboxConsoleRenderer() {
    Cleanup();
}

void XboxConsoleRenderer::AddLogLine(const std::string& line) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    // Split on newlines if multiple lines in a single log
    size_t start = 0;
    while (start < line.size()) {
        size_t end = line.find('\n', start);
        if (end == std::string::npos) {
            end = line.size();
        }
        std::string sub = line.substr(start, end - start);
        if (!sub.empty() && sub.back() == '\r') {
            sub.pop_back();
        }
        if (!sub.empty()) {
            m_logLines.push_back(sub);
            if (m_logLines.size() > 45) {
                m_logLines.pop_front();
            }
        }
        start = end + 1;
    }
}

void XboxConsoleRenderer::SetHalted(bool halted, const std::string& errorMsg) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_halted = halted;
    if (!errorMsg.empty() && errorMsg != m_haltError) {
        m_haltError = errorMsg;
        m_logLines.push_back("[HALT] " + errorMsg);
        if (m_logLines.size() > 45) {
            m_logLines.pop_front();
        }
    }
}

void XboxConsoleRenderer::UploadFontTexture() {
    if (m_fontTexture != 0) return;

    const int TEX_W = 128;
    const int TEX_H = 64;
    std::vector<uint8_t> pixels(TEX_W * TEX_H, 0);

    for (int c = 0; c < 128; ++c) {
        int charGridX = (c % 16) * 8;
        int charGridY = (c / 16) * 8;

        for (int y = 0; y < 8; ++y) {
            uint8_t row = font8x8_basic[c][y];
            for (int x = 0; x < 8; ++x) {
                bool isSet = (row >> x) & 1;
                pixels[(charGridY + y) * TEX_W + (charGridX + x)] = isSet ? 255 : 0;
            }
        }
    }

    glGenTextures(1, &m_fontTexture);
    glBindTexture(GL_TEXTURE_2D, m_fontTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, TEX_W, TEX_H, 0, GL_ALPHA, GL_UNSIGNED_BYTE, pixels.data());
}

void XboxConsoleRenderer::InitGL() {
    if (m_initialized) return;

    UploadFontTexture();

    const char* vsSource =
        "attribute vec2 aPos;\n"
        "attribute vec2 aTexCoord;\n"
        "attribute vec3 aColor;\n"
        "varying vec2 vTexCoord;\n"
        "varying vec3 vColor;\n"
        "void main() {\n"
        "    gl_Position = vec4(aPos, 0.0, 1.0);\n"
        "    vTexCoord = aTexCoord;\n"
        "    vColor = aColor;\n"
        "}\n";

    const char* fsSource =
        "precision mediump float;\n"
        "varying vec2 vTexCoord;\n"
        "varying vec3 vColor;\n"
        "uniform sampler2D uTexture;\n"
        "void main() {\n"
        "    float a = texture2D(uTexture, vTexCoord).a;\n"
        "    if (a < 0.2) discard;\n"
        "    gl_FragColor = vec4(vColor, 1.0);\n"
        "}\n";

    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vsSource, nullptr);
    glCompileShader(vs);

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fsSource, nullptr);
    glCompileShader(fs);

    m_program = glCreateProgram();
    glAttachShader(m_program, vs);
    glAttachShader(m_program, fs);
    glLinkProgram(m_program);

    glDeleteShader(vs);
    glDeleteShader(fs);

    m_posAttrib = glGetAttribLocation(m_program, "aPos");
    m_texAttrib = glGetAttribLocation(m_program, "aTexCoord");
    m_colAttrib = glGetAttribLocation(m_program, "aColor");

    glGenBuffers(1, &m_vbo);

    m_initialized = true;
}

void XboxConsoleRenderer::DrawChar(float x, float y, float w, float h, char c, float r, float g, float b, std::vector<float>& v) {
    uint8_t uc = static_cast<uint8_t>(c);
    if (uc >= 128) uc = '?';

    float u0 = static_cast<float>((uc % 16) * 8) / 128.0f;
    float v0 = static_cast<float>((uc / 16) * 8) / 64.0f;
    float u1 = u0 + (8.0f / 128.0f);
    float v1 = v0 + (8.0f / 64.0f);

    float x1 = x + w;
    float y1 = y - h;

    // Triangle 1
    v.insert(v.end(), {x, y, u0, v0, r, g, b});
    v.insert(v.end(), {x, y1, u0, v1, r, g, b});
    v.insert(v.end(), {x1, y1, u1, v1, r, g, b});

    // Triangle 2
    v.insert(v.end(), {x, y, u0, v0, r, g, b});
    v.insert(v.end(), {x1, y1, u1, v1, r, g, b});
    v.insert(v.end(), {x1, y, u1, v0, r, g, b});
}

void XboxConsoleRenderer::DrawString(float x, float y, float charW, float charH, const std::string& text, float r, float g, float b, std::vector<float>& vertices) {
    float curX = x;
    for (char c : text) {
        if (c == '\t') {
            curX += charW * 4;
            continue;
        }
        if (curX + charW > 0.98f) break; // Truncate at right margin
        DrawChar(curX, y, charW, charH, c, r, g, b, vertices);
        curX += charW;
    }
}

void XboxConsoleRenderer::Render(float screenAspect, float timeSec) {
    if (!m_initialized) {
        InitGL();
    }

    // Pure black background for clean legibility; dark crimson if halted with error
    if (m_halted) {
        glClearColor(0.14f, 0.02f, 0.02f, 1.0f);
    } else {
        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    std::vector<std::string> linesSnapshot;
    bool halted = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        linesSnapshot.assign(m_logLines.begin(), m_logLines.end());
        halted = m_halted;
    }

    std::vector<float> vertices;
    vertices.reserve(4096 * 7);

    // Font dimensions calibrated for 16:9 TV console display
    const float charW = 0.019f;
    const float charH = 0.038f;
    const float lineSpacing = 0.042f;

    // Header bar
    DrawString(-0.92f, 0.92f, charW, charH, "=== BombSquad Xbox Series Console (Live Diagnostics) ===", 0.35f, 0.85f, 1.0f, vertices);

    // Spinner glyph in top-right corner to show active render loop
    const char spinnerChars[] = {'|', '/', '-', '\\'};
    char spinChar = spinnerChars[static_cast<int>(timeSec * 8.0f) % 4];
    float spinR = halted ? 1.0f : 0.2f;
    float spinG = halted ? 0.2f : 1.0f;
    float spinB = halted ? 0.2f : 0.4f;
    DrawChar(0.90f, 0.92f, charW * 1.5f, charH * 1.5f, spinChar, spinR, spinG, spinB, vertices);

    // Divider line
    DrawString(-0.92f, 0.87f, charW, charH * 0.5f, "-----------------------------------------------------------------------------------------", 0.3f, 0.4f, 0.5f, vertices);

    // Calculate visible lines (display up to 34 most recent lines)
    int maxVisibleLines = 34;
    int totalLines = static_cast<int>(linesSnapshot.size());
    int startIdx = (totalLines > maxVisibleLines) ? (totalLines - maxVisibleLines) : 0;

    float currentY = 0.82f;
    for (int i = startIdx; i < totalLines; ++i) {
        const std::string& line = linesSnapshot[i];

        // Color coding by log content
        float r = 0.85f, g = 0.85f, b = 0.85f;
        if (line.find("ERROR") != std::string::npos || line.find("FATAL") != std::string::npos ||
            line.find("Traceback") != std::string::npos || line.find("Exception") != std::string::npos ||
            line.find("HALT") != std::string::npos) {
            r = 1.0f; g = 0.25f; b = 0.25f; // Bright red
        } else if (line.find("SUCCESS") != std::string::npos || line.find("OK") != std::string::npos) {
            r = 0.25f; g = 1.0f; b = 0.35f; // Bright green
        } else if (line.find("WARNING") != std::string::npos || line.find("Check") != std::string::npos) {
            r = 1.0f; g = 0.85f; b = 0.3f;  // Yellow
        } else if (line.find("===") != std::string::npos || line.find("[Main]") != std::string::npos || line.find("[App]") != std::string::npos) {
            r = 0.35f; g = 0.75f; b = 1.0f; // Cyan
        }

        DrawString(-0.92f, currentY, charW, charH, line, r, g, b, vertices);
        currentY -= lineSpacing;
    }

    // Bottom status bar
    if (halted) {
        DrawString(-0.92f, -0.92f, charW, charH, "STATUS: PROCESS HALTED SAFELY. Check logs above. App will NOT close.", 1.0f, 0.2f, 0.2f, vertices);
    } else {
        DrawString(-0.92f, -0.92f, charW, charH, "STATUS: Initializing Ballistica Core Engine... (Do not close)", 0.4f, 0.9f, 0.5f, vertices);
    }

    if (!vertices.empty()) {
        glUseProgram(m_program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_fontTexture);
        GLint texUniform = glGetUniformLocation(m_program, "uTexture");
        if (texUniform != -1) {
            glUniform1i(texUniform, 0);
        }

        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_DRAW);

        glEnableVertexAttribArray(m_posAttrib);
        glVertexAttribPointer(m_posAttrib, 2, GL_FLOAT, GL_FALSE, 7 * sizeof(float), nullptr);

        glEnableVertexAttribArray(m_texAttrib);
        glVertexAttribPointer(m_texAttrib, 2, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));

        glEnableVertexAttribArray(m_colAttrib);
        glVertexAttribPointer(m_colAttrib, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<const void*>(4 * sizeof(float)));

        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 7));

        glDisableVertexAttribArray(m_posAttrib);
        glDisableVertexAttribArray(m_texAttrib);
        glDisableVertexAttribArray(m_colAttrib);

        // Reset OpenGL ES states cleanly for Ballistica
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glUseProgram(0);
    }
}

void XboxConsoleRenderer::Cleanup() {
    if (m_vbo != 0) {
        glDeleteBuffers(1, &m_vbo);
        m_vbo = 0;
    }
    if (m_program != 0) {
        glDeleteProgram(m_program);
        m_program = 0;
    }
    if (m_fontTexture != 0) {
        glDeleteTextures(1, &m_fontTexture);
        m_fontTexture = 0;
    }
    m_initialized = false;
}

} // namespace BombSquad
