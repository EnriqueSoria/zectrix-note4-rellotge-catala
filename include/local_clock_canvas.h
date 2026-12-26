#pragma once
#include "local_clock_font.h"
#include "local_clock_logic.h"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace local_clock {
class Canvas {
public:
  static constexpr int width = 400, height = 300, stride = 52, header = 62;
  std::array<uint8_t, header + stride * height> bytes;
  Canvas() { clear(); }
  void clear() {
    bytes.fill(255);
    std::fill(bytes.begin(), bytes.begin() + header, 0);
    bytes[0] = 'B'; bytes[1] = 'M';
    put32(2, bytes.size()); put32(10, header); put32(14, 40);
    put32(18, width); put32(22, height); put16(26, 1); put16(28, 1);
    put32(34, stride * height); put32(46, 2);
    bytes[58] = bytes[59] = bytes[60] = 255;
  }
  void pixel(int x, int y) {
    if (x >= 0 && x < width && y >= 0 && y < height)
      bytes[header + (height - y - 1) * stride + x / 8] &= ~(0x80 >> (x % 8));
  }
  void line(int y) { for (int x = 23; x < 377; ++x) { pixel(x, y); pixel(x, y + 1); } }
  static int text_width(const std::string &text, const Font &font) {
    int width = 0;
    for (size_t i = 0; i < text.size();) width += glyph(next(text, i), font).advance;
    return width;
  }
  void text(int x, int y, const std::string &text, const Font &font) {
    for (size_t i = 0; i < text.size();) {
      const Glyph &g = glyph(next(text, i), font);
      const int row_bytes = (g.width + 7) / 8;
      for (int gy = 0; gy < font.height; ++gy)
        for (int gx = 0; gx < g.width; ++gx)
          if (font.data[g.offset + gy * row_bytes + gx / 8] & (0x80 >> (gx % 8))) pixel(x + gx, y + gy);
      x += g.advance;
    }
  }
  static std::vector<std::string> wrap(const std::string &text, const Font &font, int max_width) {
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start < text.size()) {
      const auto end = text.find(' ', start);
      const auto word = text.substr(start, end == std::string::npos ? end : end - start);
      const auto proposed = line.empty() ? word : line + " " + word;
      if (!line.empty() && text_width(proposed, font) > max_width) { lines.push_back(line); line = word; }
      else line = proposed;
      if (end == std::string::npos) break;
      start = end + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
  }
  void clock(const tm *local) {
    clear();
    text(23, 18, "QUINA HORA ÉS?", small_font);
    const std::string label = "SENSE SERVIDOR";
    text(377 - text_width(label, small_font), 18, label, small_font);
    line(44); line(240);
    const auto words = wrap(local ? phrase(local->tm_hour, local->tm_min) : "Hora pendent. Prem OK per sincronitzar", large_font, 354);
    int y = 58 + std::max(0, (174 - static_cast<int>(words.size()) * large_font.height) / 2);
    for (const auto &word_line : words) { text(23, y, word_line, large_font); y += large_font.height; }
    if (local) {
      char digital[6]; std::snprintf(digital, sizeof(digital), "%02d:%02d", local->tm_hour, local->tm_min);
      text(23, 259, date(*local), small_font);
      text(377 - text_width(digital, large_font), 249, digital, large_font);
    } else text(23, 257, "Configura Wi-Fi amb AMUNT en reiniciar", small_font);
  }
private:
  void put16(size_t offset, uint16_t value) { for (int n = 0; n < 2; ++n) bytes[offset+n] = value >> (n*8); }
  void put32(size_t offset, uint32_t value) { for (int n = 0; n < 4; ++n) bytes[offset+n] = value >> (n*8); }
  static uint32_t next(const std::string &text, size_t &i) {
    const uint8_t a = text[i++];
    if (a < 128) return a;
    if ((a & 0xe0) == 0xc0 && i < text.size()) { const uint8_t b = text[i++]; return ((a & 31) << 6) | (b & 63); }
    if ((a & 0xf0) == 0xe0 && i + 1 < text.size()) { const uint8_t b = text[i++], c = text[i++]; return ((a & 15) << 12) | ((b & 63) << 6) | (c & 63); }
    return '?';
  }
  static const Glyph &glyph(uint32_t code, const Font &font) {
    for (size_t i = 0; i < font.count; ++i) if (font.glyphs[i].code == code) return font.glyphs[i];
    return font.glyphs['?' - 32];
  }
};
} // namespace local_clock
