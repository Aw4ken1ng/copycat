#pragma once
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdint>

class Canvas {
public:
    int width, height;
    std::vector<uint32_t> pixels;

    Canvas(int w, int h) : width(w), height(h), pixels(w * h, 0xFF0A0B0D) {}

    void Clear(uint32_t color) {
        std::fill(pixels.begin(), pixels.end(), color);
    }

    void PutPixel(int x, int y, uint32_t color) {
        if (x >= 0 && x < width && y >= 0 && y < height) {
            pixels.at(y * width + x) = color;
        }
    }

    void FillRect(int x, int y, int w, int h, uint32_t color) {
        int x0 = std::max(0, x);
        int y0 = std::max(0, y);
        int x1 = std::min(width, x + w);
        int y1 = std::min(height, y + h);
        for (int py = y0; py < y1; ++py) {
            for (int px = x0; px < x1; ++px) {
                pixels.at(py * width + px) = color;
            }
        }
    }

    void DrawRect(int x, int y, int w, int h, uint32_t color) {
        FillRect(x, y, w, 1, color);
        FillRect(x, y + h - 1, w, 1, color);
        FillRect(x, y, 1, h, color);
        FillRect(x + w - 1, y, 1, h, color);
    }

    void FillCircle(int cx, int cy, int r, uint32_t color) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (dx * dx + dy * dy <= r * r) {
                    PutPixel(cx + dx, cy + dy, color);
                }
            }
        }
    }

    void DrawLine(int x0, int y0, int x1, int y1, uint32_t color, int thickness = 1) {
        int dx = std::abs(x1 - x0);
        int dy = std::abs(y1 - y0);
        int sx = (x0 < x1) ? 1 : -1;
        int sy = (y0 < y1) ? 1 : -1;
        int err = dx - dy;
        int r = thickness / 2;

        while (true) {
            if (thickness <= 1) PutPixel(x0, y0, color);
            else FillCircle(x0, y0, r, color);

            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x0 += sx; }
            if (e2 < dx)  { err += dx; y0 += sy; }
        }
    }

    void DrawArrow(int x0, int y0, int x1, int y1, uint32_t color, int thickness = 2) {
        DrawLine(x0, y0, x1, y1, color, thickness);
        float dx = (float)(x1 - x0);
        float dy = (float)(y1 - y0);
        float len = std::hypot(dx, dy);
        if (len < 6.0f) return;

        float ux = dx / len;
        float uy = dy / len;
        float arrowLen = 10.0f;
        float arrowW = 5.0f;

        int bx1 = (int)std::round(x1 - ux * arrowLen - uy * arrowW);
        int by1 = (int)std::round(y1 - uy * arrowLen + ux * arrowW);
        int bx2 = (int)std::round(x1 - ux * arrowLen + uy * arrowW);
        int by2 = (int)std::round(y1 - uy * arrowLen - ux * arrowW);

        DrawLine(x1, y1, bx1, by1, color, thickness);
        DrawLine(x1, y1, bx2, by2, color, thickness);
    }

    void DrawBezier(float x0, float y0, float x1, float y1, uint32_t color, int thickness = 2) {
        float dist = std::max(45.0f, std::abs(x1 - x0) * 0.5f);
        float cx0 = x0 + dist, cy0 = y0;
        float cx1 = x1 - dist, cy1 = y1;

        const int steps = 40;
        int prevX = (int)std::round(x0);
        int prevY = (int)std::round(y0);

        for (int i = 1; i <= steps; ++i) {
            float t = (float)i / steps;
            float u = 1.0f - t;
            float px = u*u*u*x0 + 3*u*u*t*cx0 + 3*u*t*t*cx1 + t*t*t*x1;
            float py = u*u*u*y0 + 3*u*u*t*cy0 + 3*u*t*t*cy1 + t*t*t*y1;
            int ix = (int)std::round(px);
            int iy = (int)std::round(py);
            DrawLine(prevX, prevY, ix, iy, color, thickness);
            prevX = ix;
            prevY = iy;
        }
    }

    void DrawDotGrid(float camX, float camY, float step, uint32_t color) {
        if (step < 8.0f) return;
        float startX = std::fmod(camX, step);
        if (startX < 0) startX += step;
        float startY = std::fmod(camY, step);
        if (startY < 0) startY += step;

        for (float y = startY; y < height; y += step) {
            for (float x = startX; x < width; x += step) {
                PutPixel((int)std::round(x), (int)std::round(y), color);
            }
        }
    }

    static void GetGlyph5x7(char c, uint8_t outRows[7]) {
        for (int i = 0; i < 7; ++i) outRows[i] = 0;
        if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';

        auto set = [&](uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3, uint8_t r4, uint8_t r5, uint8_t r6) {
            outRows[0]=r0; outRows[1]=r1; outRows[2]=r2; outRows[3]=r3; outRows[4]=r4; outRows[5]=r5; outRows[6]=r6;
        };

        switch (c) {
        case 'A': set(0x0E,0x11,0x11,0x1F,0x11,0x11,0x11); break;
        case 'B': set(0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E); break;
        case 'C': set(0x0E,0x11,0x10,0x10,0x10,0x11,0x0E); break;
        case 'D': set(0x1E,0x11,0x11,0x11,0x11,0x11,0x1E); break;
        case 'E': set(0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F); break;
        case 'F': set(0x1F,0x10,0x10,0x1E,0x10,0x10,0x10); break;
        case 'G': set(0x0E,0x11,0x10,0x17,0x11,0x11,0x0F); break;
        case 'H': set(0x11,0x11,0x11,0x1F,0x11,0x11,0x11); break;
        case 'I': set(0x0E,0x04,0x04,0x04,0x04,0x04,0x0E); break;
        case 'J': set(0x07,0x02,0x02,0x02,0x02,0x12,0x0C); break;
        case 'K': set(0x11,0x12,0x14,0x18,0x14,0x12,0x11); break;
        case 'L': set(0x10,0x10,0x10,0x10,0x10,0x10,0x1F); break;
        case 'M': set(0x11,0x1B,0x15,0x15,0x11,0x11,0x11); break;
        case 'N': set(0x11,0x19,0x15,0x13,0x11,0x11,0x11); break;
        case 'O': set(0x0E,0x11,0x11,0x11,0x11,0x11,0x0E); break;
        case 'P': set(0x1E,0x11,0x11,0x1E,0x10,0x10,0x10); break;
        case 'Q': set(0x0E,0x11,0x11,0x11,0x15,0x12,0x0D); break;
        case 'R': set(0x1E,0x11,0x11,0x1E,0x14,0x12,0x11); break;
        case 'S': set(0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E); break;
        case 'T': set(0x1F,0x04,0x04,0x04,0x04,0x04,0x04); break;
        case 'U': set(0x11,0x11,0x11,0x11,0x11,0x11,0x0E); break;
        case 'V': set(0x11,0x11,0x11,0x11,0x11,0x0A,0x04); break;
        case 'W': set(0x11,0x11,0x11,0x15,0x15,0x1B,0x11); break;
        case 'X': set(0x11,0x11,0x0A,0x04,0x0A,0x11,0x11); break;
        case 'Y': set(0x11,0x11,0x0A,0x04,0x04,0x04,0x04); break;
        case 'Z': set(0x1F,0x01,0x02,0x04,0x08,0x10,0x1F); break;
        case '0': set(0x0E,0x11,0x13,0x15,0x19,0x11,0x0E); break;
        case '1': set(0x04,0x0C,0x04,0x04,0x04,0x04,0x0E); break;
        case '2': set(0x0E,0x11,0x01,0x02,0x04,0x08,0x1F); break;
        case '3': set(0x1F,0x02,0x04,0x02,0x01,0x11,0x0E); break;
        case '4': set(0x02,0x06,0x0A,0x12,0x1F,0x02,0x02); break;
        case '5': set(0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E); break;
        case '6': set(0x06,0x08,0x10,0x1E,0x11,0x11,0x0E); break;
        case '7': set(0x1F,0x01,0x02,0x04,0x08,0x08,0x08); break;
        case '8': set(0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E); break;
        case '9': set(0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C); break;
        case '+': set(0x00,0x04,0x04,0x1F,0x04,0x04,0x00); break;
        case '-': set(0x00,0x00,0x00,0x1F,0x00,0x00,0x00); break;
        case '*': set(0x00,0x15,0x0E,0x1F,0x0E,0x15,0x00); break;
        case '/': set(0x01,0x02,0x02,0x04,0x08,0x08,0x10); break;
        case '=': set(0x00,0x00,0x1F,0x00,0x1F,0x00,0x00); break;
        case '>': set(0x08,0x04,0x02,0x01,0x02,0x04,0x08); break;
        case '<': set(0x02,0x04,0x08,0x10,0x08,0x04,0x02); break;
        case '?': set(0x0E,0x11,0x01,0x02,0x04,0x00,0x04); break;
        case '!': set(0x04,0x04,0x04,0x04,0x04,0x00,0x04); break;
        case '&': set(0x0C,0x12,0x14,0x08,0x15,0x12,0x0D); break;
        case '^': set(0x04,0x0A,0x11,0x00,0x00,0x00,0x00); break;
        case '(': set(0x02,0x04,0x08,0x08,0x08,0x04,0x02); break;
        case ')': set(0x08,0x04,0x02,0x02,0x02,0x04,0x08); break;
        case ',': set(0x00,0x00,0x00,0x00,0x04,0x04,0x08); break;
        case '.': set(0x00,0x00,0x00,0x00,0x00,0x0C,0x0C); break;
        case ':': set(0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00); break;
        case '_': set(0x00,0x00,0x00,0x00,0x00,0x00,0x1F); break;
        default: break;
        }
    }

    int MeasureTextWidth(const std::string& text, int scale = 1) const {
        int step = (scale == 1) ? 2 : 3;
        return (int)text.size() * 6 * step;
    }

    int MeasureTextWidthScaled(const std::string& text, float zoom) const {
        float step = 2.0f * zoom;
        return (int)std::round(text.size() * 6.0f * step);
    }

    void DrawText(int x, int y, const std::string& text, uint32_t color, int scale = 1) {
        if (scale < 1) return;
        int step = (scale == 1) ? 2 : 3;
        int dotSize = 2;
        int charAdvance = 6 * step;

        int cursorX = x;
        for (char c : text) {
            uint8_t rows[7];
            GetGlyph5x7(c, rows);
            for (int r = 0; r < 7; ++r) {
                for (int col = 0; col < 5; ++col) {
                    if (rows[r] & (1 << (4 - col))) {
                        FillRect(cursorX + col * step, y + r * step, dotSize, dotSize, color);
                    }
                }
            }
            cursorX += charAdvance;
        }
    }

    // Дробный рендеринг матричного шрифта 5x7 под любой масштаб камеры (zoom)
    void DrawTextScaled(int x, int y, const std::string& text, uint32_t color, float zoom) {
        if (text.empty() || zoom < 0.25f) return;
        if (std::abs(zoom - 1.0f) < 0.03f) {
            DrawText(x, y, text, color, 1);
            return;
        }

        float step = 2.0f * zoom;
        int dotSize = std::max(1, (int)std::round(2.0f * zoom));
        float charAdvance = 6.0f * step;

        float cursorX = (float)x;
        for (char c : text) {
            uint8_t rows[7];
            GetGlyph5x7(c, rows);
            for (int r = 0; r < 7; ++r) {
                int py = y + (int)std::round(r * step);
                for (int col = 0; col < 5; ++col) {
                        if (rows[r] & (1 << (4 - col))) {
                        int px = (int)std::round(cursorX + col * step);
                        if (dotSize == 1) PutPixel(px, py, color);
                        else FillRect(px, py, dotSize, dotSize, color);
                    }
                }
            }
            cursorX += charAdvance;
        }
    }
};