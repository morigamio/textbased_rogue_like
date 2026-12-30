#pragma once

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

class Console {
public:
    Console(short columns, short rows) {
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        GetConsoleMode(out, &mode);
        SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        SetConsoleOutputCP(CP_UTF8);
        resize(out, columns, rows);
        std::cout << "\033[?1049h\033[?25l" << std::flush;
    }

    ~Console() { std::cout << "\033[0m\033[?25h\033[?1049l" << std::flush; }

    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

private:
    static void resize(HANDLE out, short columns, short rows) {
        SMALL_RECT smallest{0, 0, 1, 1};
        SetConsoleWindowInfo(out, TRUE, &smallest);
        SetConsoleScreenBufferSize(out, {columns, rows});
        SMALL_RECT window{0, 0, static_cast<short>(columns - 1), static_cast<short>(rows - 1)};
        SetConsoleWindowInfo(out, TRUE, &window);
    }
};

inline std::vector<std::string> glyphs(std::string_view text) {
    std::vector<std::string> result;
    for (std::size_t i = 0; i < text.size();) {
        auto lead = static_cast<unsigned char>(text[i]);
        std::size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        result.emplace_back(text.substr(i, length));
        i += length;
    }
    return result;
}

inline std::vector<std::string> wrap(std::string_view text, int width) {
    std::vector<std::string> lines;
    std::string line;
    int lineWidth = 0;
    for (std::size_t start = 0; start <= text.size();) {
        std::size_t end = std::min(text.find(' ', start), text.size());
        std::string_view word = text.substr(start, end - start);
        int wordWidth = static_cast<int>(glyphs(word).size());
        if (lineWidth > 0 && lineWidth + 1 + wordWidth > width) {
            lines.push_back(line);
            line.clear();
            lineWidth = 0;
        } else if (start > 0) {
            line += ' ';
            ++lineWidth;
        }
        line += word;
        lineWidth += wordWidth;
        start = end + 1;
    }
    if (lineWidth > 0) {
        lines.push_back(line);
    }
    return lines;
}

struct Cell {
    std::string glyph = " ";
    std::uint8_t color = 7;
    std::uint8_t background = 0;

    bool operator==(const Cell&) const = default;
};

class Screen {
public:
    Screen(int width, int height) : width(width), height(height), front(width * height), back(width * height) {}

    void put(int x, int y, Cell cell) {
        if (x >= 0 && y >= 0 && x < width && y < height) {
            back[y * width + x] = std::move(cell);
        }
    }

    void text(int x, int y, std::string_view text, std::uint8_t color, std::uint8_t background = 0) {
        for (std::string& glyph : glyphs(text)) {
            put(x++, y, {std::move(glyph), color, background});
        }
    }

    void fill(int x, int y, int fillWidth, int fillHeight, std::uint8_t background) {
        for (int j = y; j < y + fillHeight; ++j) {
            for (int i = x; i < x + fillWidth; ++i) {
                put(i, j, {" ", 7, background});
            }
        }
    }

    void box(int x, int y, int boxWidth, int boxHeight, std::string_view title, std::uint8_t frame, std::uint8_t titleColor,
             std::uint8_t background = 0) {
        int right = x + boxWidth - 1;
        int bottom = y + boxHeight - 1;
        fill(x + 1, y + 1, boxWidth - 2, boxHeight - 2, background);
        for (int i = x + 1; i < right; ++i) {
            put(i, y, {"═", frame, background});
            put(i, bottom, {"═", frame, background});
        }
        for (int i = y + 1; i < bottom; ++i) {
            put(x, i, {"║", frame, background});
            put(right, i, {"║", frame, background});
        }
        put(x, y, {"╔", frame, background});
        put(right, y, {"╗", frame, background});
        put(x, bottom, {"╚", frame, background});
        put(right, bottom, {"╝", frame, background});
        if (!title.empty()) {
            text(x + 2, y, " " + std::string(title) + " ", titleColor, background);
        }
    }

    void present() {
        std::string output;
        for (int i = 0; i < static_cast<int>(back.size()); ++i) {
            if (back[i] == front[i]) {
                continue;
            }
            const Cell& cell = back[i];
            output += "\033[" + std::to_string(i / width + 1) + ';' + std::to_string(i % width + 1) + "H\033[48;5;" +
                      std::to_string(cell.background) + ";38;5;" + std::to_string(cell.color) + 'm' + cell.glyph;
        }
        front = back;
        std::fill(back.begin(), back.end(), Cell{});
        std::cout << output << std::flush;
    }

private:
    int width;
    int height;
    std::vector<Cell> front;
    std::vector<Cell> back;
};
