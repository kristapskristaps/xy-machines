/// @file Bounded RGB565 overlay on the stock compositor's completed frame.
#pragma once
#include <opxy/extension/Recorder.hpp>
#include <opxy/types.hpp>
namespace album_view {
using opxy::u32;
using Pixel = unsigned short;
constexpr Pixel ink = 0xce59, grey = 0x94b2, red = 0xf986;
/// Album lettering and shapes in the visible 480 by 220 area.
struct View {
    const opxy::recorder::Panel& panel;
    void box(u32 x, u32 y, u32 w, u32 h, Pixel color)
    {
        panel.fill(panel.context, x, y, w, h, color);
    }
    void disc(u32 x, u32 y, u32 radius, Pixel color)
    {
        u32 half = radius;
        for (u32 dy = 0; dy <= radius; ++dy) {
            while (half * half + dy * dy > radius * radius) {
                --half;
            }
            box(x - half, y + dy, 2 * half + 1, 1, color);
            if (dy) {
                box(x - half, y - dy, 2 * half + 1, 1, color);
            }
        }
    }
    /// Five by seven lettering, numeric glyphs followed by capitals.
    void glyph(u32 x, u32 y, u32 z, char c, Pixel color)
    {
        static constexpr unsigned char font[][5] = {
            {62, 81, 73, 69, 62},  {0, 66, 127, 64, 0},    {98, 81, 73, 73, 70},
            {34, 65, 73, 73, 54},  {24, 20, 18, 127, 16},  {39, 69, 69, 69, 57},
            {60, 74, 73, 73, 48},  {1, 113, 9, 5, 3},      {54, 73, 73, 73, 54},
            {6, 73, 73, 41, 30},   {126, 17, 17, 17, 126}, {127, 73, 73, 73, 54},
            {62, 65, 65, 65, 34},  {127, 65, 65, 34, 28},  {127, 73, 73, 73, 65},
            {127, 9, 9, 9, 1},     {62, 65, 73, 73, 122},  {127, 8, 8, 8, 127},
            {0, 65, 127, 65, 0},   {32, 64, 65, 63, 1},    {127, 8, 20, 34, 65},
            {127, 64, 64, 64, 64}, {127, 2, 12, 2, 127},   {127, 4, 8, 16, 127},
            {62, 65, 65, 65, 62},  {127, 9, 9, 9, 6},      {62, 65, 81, 33, 94},
            {127, 9, 25, 41, 70},  {38, 73, 73, 73, 50},   {1, 1, 127, 1, 1},
            {63, 64, 64, 64, 63},  {31, 32, 64, 32, 31},   {63, 64, 56, 64, 63},
            {99, 20, 8, 20, 99},   {3, 4, 120, 4, 3},      {97, 81, 73, 69, 67},
            {0, 0, 36, 0, 0}};
        if (c == ' ') {
            return;
        }
        const u32 index = c == ':' ? 36 : c >= 'A' ? 10 + c - 'A' : c - '0';
        if (index > 36) {
            return;
        }
        for (u32 i = 0; i < 5; ++i) {
            for (u32 j = 0; j < 7; ++j) {
                if (font[index][i] & (1u << j)) {
                    box(x + i * z, y + j * z, z, z, color);
                }
            }
        }
    }
    void label(u32 x, u32 y, u32 z, const char* s, Pixel color)
    {
        for (; *s; ++s, x += 6 * z) {
            glyph(x, y, z, *s, color);
        }
    }
    void number(u32 x, u32 y, u32 z, u32 n, u32 digits)
    {
        while (digits) {
            --digits;
            glyph(x + digits * 6 * z, y, z, '0' + n % 10, ink);
            n /= 10;
        }
    }
    void timer(u32 x, u32 y, u32 z, u32 seconds)
    {
        number(x, y, z, seconds / 3600, 2);
        glyph(x + 12 * z, y, z, ':', grey);
        number(x + 18 * z, y, z, (seconds / 60) % 60, 2);
        glyph(x + 30 * z, y, z, ':', grey);
        number(x + 36 * z, y, z, seconds % 60, 2);
    }
};
/// The small badge never draws while idle. Holding MIX replaces the page until
/// release.
inline void draw(const opxy::recorder::Panel& panel)
{
    using namespace opxy::recorder;
    const u32 seconds = panel.seconds, id = panel.take;
    const Phase state = panel.phase;
    const bool full = panel.expanded;
    if (!full && state == Ready) {
        return;
    }
    const char* text = state == DeleteFailed  ? "DEL ERROR"
                       : state == Deleting    ? "DELETING"
                       : state == Ready       ? "READY"
                       : state == Opening     ? "OPENING"
                       : state == Recording   ? "REC"
                       : state == Finishing   ? "SAVING"
                       : state == Complete    ? "SAVED"
                       : state == WriteError  ? "DISK ERROR"
                       : state == Overrun     ? "PARTIAL"
                       : state == Unavailable ? "NOT READY"
                       : state == Stopped     ? "STOPPED"
                       : state == Playing     ? "PLAY"
                       : state == Paused      ? "PAUSE"
                       : state == Buffering   ? "LOADING"
                       : state == Empty       ? "NO TAKES"
                       : state == ReadError   ? "READ ERROR"
                                              : "UNDERRUN";
    const Pixel color =
        state == Recording || (state > Complete && state < Stopped) || state > Empty ? red : ink;
    View v{panel};
    if (!full) {
        v.box(398, 25, 82, 15, 0);
        v.disc(406, 32, 3, color);
        if (state == Recording || state == Playing) {
            v.timer(418, 29, 1, seconds);
        } else {
            v.label(416, 29, 1, text, color);
        }
        return;
    }
    v.box(0, 0, 480, 220, 0);
    if (state == ConfirmCancel || state == ConfirmDelete) {
        const bool remove = state == ConfirmDelete;
        v.label(12, 10, 2, "ALBUM", grey);
        v.label(302, 10, 2, "CANNOT UNDO", red);
        v.label(48, 47, 4, "DELETE TAKE", ink);
        v.number(336, 47, 4, id, 4);
        v.timer(193, 90, 2, panel.duration);
        v.box(30, 124, 198, 45, remove ? 0x3186 : ink);
        v.box(252, 124, 198, 45, remove ? red : 0x3186);
        v.label(76, 136, 3, "CANCEL", remove ? ink : 0);
        v.label(298, 136, 3, "DELETE", remove ? 0 : ink);
        v.label(36, 190, 2, "1 CHOOSE   PLAY ENTER   STOP BACK", grey);
        return;
    }
    v.label(12, 10, 2, "ALBUM", ink);
    v.label(123, 10, 2, "TAKE", grey);
    v.number(181, 10, 2, id, 4);
    v.label(327, 10, 2, text, color);
    v.disc(312, 17, 5, color);
    v.disc(102, 128, 80, grey);
    v.disc(102, 128, 79, 0x18c3);
    v.disc(102, 128, 61, 0x3186);
    v.disc(102, 128, 59, 0x18c3);
    v.disc(102, 128, 43, 0x3186);
    v.disc(102, 128, 41, 0x18c3);
    v.disc(102, 128, 26, ink);
    v.disc(102, 128, 4, 0);
    const u32 total = panel.duration;
    const u32 shift = state >= Stopped && total ? (seconds > total ? 40 : seconds * 40 / total)
                                                : (seconds < 8100 ? seconds / 202 : 40);
    for (u32 i = 0; i < 69; ++i) {
        v.box(184 - (14 + shift) * i / 68, 65 + i, 5, 1, grey);
    }
    v.disc(186, 65, 10, ink);
    v.disc(186, 65, 6, 0x3186);
    v.box(166 - shift, 125, 13, 16, ink);
    v.timer(224, 62, 5, seconds);
    if (state >= Stopped) {
        v.box(225, 115, 230, 3, 0x3186);
        if (total) {
            v.box(225, 115, 230 * (seconds > total ? total : seconds) / total, 3, ink);
        }
        v.label(225, 131, 2, "LENGTH", grey);
        v.timer(360, 131, 2, total);
        const u32 level = panel.level;
        v.label(225, 160, 2, "3 VOL", grey);
        v.box(304, 164, 100, 6, 0x3186);
        if (level) {
            v.box(304, 164, level, 6, ink);
        }
        v.number(420, 160, 2, level, 3);
        v.label(225, 193, 1,
                state == Stopped ? "1 TAKE  2 SEEK  PLAY  HOLD STOP DELETE"
                                 : "1 TAKE   2 SEEK   PLAY PAUSE   STOP",
                ink);
        return;
    }
    const u32 levels = panel.peaks;
    for (u32 c = 0; c < 2; ++c) {
        v.label(225, 126 + c * 22, 1, c ? "R" : "L", ink);
        const u32 peak = (levels >> (8 * c)) & 255;
        for (u32 j = 0; j < 26; ++j) {
            v.box(240 + j * 8, 124 + c * 22, 6, 11, peak > j * 10 ? (j == 25 ? red : ink) : 0x3186);
        }
    }
    v.label(225, 184, 2, "24 BIT   44100 HZ", grey);
}
} // namespace album_view
