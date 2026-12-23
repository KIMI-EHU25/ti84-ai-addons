#pragma once

// Converts answer text (ASCII / UTF-8) into TI-83+/84+ string tokens, so the
// calculator draws its own math symbols and keeps lowercase letters.
//
// ArTICL's TIVar::stringToStrVar8x cannot do this: the calculator talks to us as
// the "CALC82" endpoint, for which it uppercases everything.
//
// One token is not always one screen column (sqrt( is one token, two columns).
// The calculator program cuts rows with sub(Str,1,16), which counts tokens, so
// every line produced here is exactly `width` tokens and at most `width` columns.
//
// Arduino-free on purpose: tested on the host (tests/host/test_ti_text.cpp).
// Returned strings are raw token bytes and never contain a zero byte.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct TiToken {
    uint16_t code;   // > 0xFF means a two-byte token
    uint8_t columns; // width when drawn on the home screen
};

namespace ti_detail {

struct Pattern {
    const char *text;
    uint16_t code;
    uint8_t columns;
};

// Plain-text spellings and the Unicode characters a model may send instead.
static const Pattern kSymbols[] = {
    {"sqrt(", 0xBC, 2},
    {"\xE2\x88\x9A(", 0xBC, 2},      // √(
    {"->", 0x04, 1},
    {"\xE2\x86\x92", 0x04, 1},       // →
    {"<=", 0x6D, 1},
    {"\xE2\x89\xA4", 0x6D, 1},       // ≤
    {">=", 0x6E, 1},
    {"\xE2\x89\xA5", 0x6E, 1},       // ≥
    {"!=", 0x6F, 1},
    {"\xE2\x89\xA0", 0x6F, 1},       // ≠
    {"\xCF\x80", 0xAC, 1},           // π
    {"\xC2\xB2", 0x0D, 1},           // ²
    {"\xC2\xB3", 0x0F, 1},           // ³
    {"\xE2\x88\x92", 0x71, 1},       // − (minus sign)
    {"\xC3\x97", 0x82, 1},           // ×
    {"\xC2\xB7", 0x82, 1},           // ·
    {"\xC3\xB7", 0x83, 1},           // ÷
    {"\xCE\xB8", 0x5B, 1},           // θ
    // Greek letters (TI-83+ two-byte tokens, TI-Toolkit 8X.xml)
    {"\xCE\xB1", 0xBB9F, 1},      // α
    {"\xCE\xB2", 0xBBA0, 1},      // β
    {"\xCE\xB3", 0xBBA1, 1},      // γ
    {"\xCE\x94", 0xBBA2, 1},      // Δ
    {"\xCE\xB4", 0xBBA3, 1},      // δ
    {"\xCE\xB5", 0xBBA4, 1},      // ε
    {"\xCE\xBB", 0xBBA5, 1},      // λ
    {"\xCE\xBC", 0xBBA6, 1},      // μ
    {"\xCF\x81", 0xBBA8, 1},      // ρ
    {"\xCE\xA3", 0xBBA9, 1},      // Σ
    {"\xCE\xA9", 0xBBAC, 1},      // Ω
    {"\xCF\x87", 0xBBAE, 1},      // χ
    {"\xCF\x83", 0xBBCB, 1},      // σ
    {"\xCF\x84", 0xBBCC, 1},      // τ
};

struct Punct {
    char c;
    uint16_t code;
};

static const Punct kPunct[] = {
    {' ', 0x29},    {'!', 0x2D},    {'"', 0x2A},    {'#', 0xBBD2},  {'$', 0xBBD3},
    {'%', 0xBBDA},  {'&', 0xBBD4},  {'\'', 0xAE},   {'(', 0x10},    {')', 0x11},
    {'*', 0x82},    {'+', 0x70},    {',', 0x2B},    {'-', 0x71},    {'.', 0x3A},
    {'/', 0x83},    {':', 0x3E},    {';', 0xBBD6},  {'<', 0x6B},    {'=', 0x6A},
    {'>', 0x6C},    {'?', 0xAF},    {'@', 0xBBD1},  {'[', 0x06},    {'\\', 0xBBD7},
    {']', 0x07},    {'^', 0xF0},    {'_', 0xBBD9},  {'`', 0xBBD5},  {'{', 0x08},
    {'|', 0xBBD8},  {'}', 0x09},    {'~', 0xBBCF},
};

inline bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
inline bool isDigit(char c) { return c >= '0' && c <= '9'; }

// Token for one printable ASCII character; returns false for anything else.
inline bool asciiToken(char c, uint16_t &code) {
    if (isDigit(c) || (c >= 'A' && c <= 'Z')) {
        code = static_cast<uint16_t>(c);
        return true;
    }
    if (c >= 'a' && c <= 'k') {
        code = static_cast<uint16_t>(0xBBB0 + (c - 'a'));
        return true;
    }
    if (c >= 'l' && c <= 'z') {
        code = static_cast<uint16_t>(0xBBBC + (c - 'l'));
        return true;
    }
    for (const Punct &p : kPunct) {
        if (p.c == c) {
            code = p.code;
            return true;
        }
    }
    return false;
}

inline bool isTwoByteLead(uint8_t b) { return b == 0xBB; }

}  // namespace ti_detail

inline std::vector<TiToken> tiTokenize(const std::string &text) {
    using namespace ti_detail;
    std::vector<TiToken> out;
    const size_t n = text.size();
    size_t i = 0;

    while (i < n) {
        // Bare √ (no bracket): wrap the following number or name in brackets.
        if (text.compare(i, 3, "\xE2\x88\x9A") == 0 && text.compare(i + 3, 1, "(") != 0) {
            out.push_back({0xBC, 2});
            i += 3;
            while (i < n && (isDigit(text[i]) || isLetter(text[i]) || text[i] == '.')) {
                uint16_t code = 0;
                asciiToken(text[i++], code);
                out.push_back({code, 1});
            }
            out.push_back({0x11, 1});
            continue;
        }

        // "pi" only when it stands alone (2pi yes, pin / api no).
        if (text.compare(i, 2, "pi") == 0 && !(i > 0 && isLetter(text[i - 1])) &&
            !(i + 2 < n && isLetter(text[i + 2]))) {
            out.push_back({0xAC, 1});
            i += 2;
            continue;
        }

        // ^2 and ^3, but not the start of ^25 or ^2.5.
        if (text[i] == '^' && i + 1 < n && (text[i + 1] == '2' || text[i + 1] == '3') &&
            !(i + 2 < n && (isDigit(text[i + 2]) || text[i + 2] == '.'))) {
            out.push_back({static_cast<uint16_t>(text[i + 1] == '2' ? 0x0D : 0x0F), 1});
            i += 2;
            continue;
        }

        // Φ / φ / ϕ: the TI glyph for capital phi looks like lowercase phi, so spell
        // the standard normal cdf as Phi (capital P makes it clear).
        if (text.compare(i, 2, "\xCE\xA6") == 0 || text.compare(i, 2, "\xCF\x86") == 0 ||
            text.compare(i, 2, "\xCF\x95") == 0) {
            out.push_back({'P', 1});
            out.push_back({0xBBB7, 1});  // h
            out.push_back({0xBBB8, 1});  // i
            i += 2;
            continue;
        }

        bool matched = false;
        for (const Pattern &p : kSymbols) {
            const size_t len = std::strlen(p.text);
            if (text.compare(i, len, p.text) == 0) {
                out.push_back({p.code, p.columns});
                i += len;
                matched = true;
                break;
            }
        }
        if (matched) continue;

        uint16_t code = 0;
        if (asciiToken(text[i], code)) out.push_back({code, 1});
        i++;  // control characters and unknown UTF-8 bytes are dropped
    }

    return out;
}

inline void tiAppend(std::string &out, uint16_t code) {
    if (code > 0xFF) out += static_cast<char>(code >> 8);
    out += static_cast<char>(code & 0xFF);
}

inline std::string tiEncode(const std::string &text) {
    std::string out;
    for (const TiToken &t : tiTokenize(text)) tiAppend(out, t.code);
    return out;
}

inline size_t tiTokenCount(const std::string &tokens) {
    size_t count = 0;
    for (size_t i = 0; i < tokens.size(); i++, count++) {
        if (ti_detail::isTwoByteLead(static_cast<uint8_t>(tokens[i]))) i++;
    }
    return count;
}

// Readable form for the serial log. Keeps the on-screen width: sqrt( shows as
// "V(", pi as "p", squared as "2", the inequality signs as < > !.
inline std::string tiToAscii(const std::string &tokens) {
    std::string out;
    for (size_t i = 0; i < tokens.size(); i++) {
        uint16_t code = static_cast<uint8_t>(tokens[i]);
        if (ti_detail::isTwoByteLead(static_cast<uint8_t>(code)) && i + 1 < tokens.size()) {
            code = static_cast<uint16_t>((code << 8) | static_cast<uint8_t>(tokens[++i]));
        }
        switch (code) {
            case 0xBC: out += "V("; continue;
            case 0xAC: out += 'p'; continue;
            case 0x0D: out += '2'; continue;
            case 0x0F: out += '3'; continue;
            case 0x6D: out += '<'; continue;
            case 0x6E: out += '>'; continue;
            case 0x6F: out += '!'; continue;
            case 0x04: out += '>'; continue;
            case 0x5B: out += 'O'; continue;
            case 0xBB9F: out += "α"; continue;
            case 0xBBA0: out += "β"; continue;
            case 0xBBA1: out += "γ"; continue;
            case 0xBBA2: out += "Δ"; continue;
            case 0xBBA3: out += "δ"; continue;
            case 0xBBA4: out += "ε"; continue;
            case 0xBBA5: out += "λ"; continue;
            case 0xBBA6: out += "μ"; continue;
            case 0xBBA8: out += "ρ"; continue;
            case 0xBBA9: out += "Σ"; continue;
            case 0xBBAC: out += "Ω"; continue;
            case 0xBBAE: out += "χ"; continue;
            case 0xBBCB: out += "σ"; continue;
            case 0xBBCC: out += "τ"; continue;
            default: break;
        }
        for (char c = 0x20; c < 0x7F; c++) {
            uint16_t candidate = 0;
            if (ti_detail::asciiToken(c, candidate) && candidate == code) {
                out += c;
                break;
            }
        }
    }
    return out;
}

// Word-wraps one paragraph into screen lines of token bytes (see top comment).
inline std::vector<std::string> tiWrap(const std::string &paragraph, size_t width) {
    std::vector<std::string> lines;
    std::string line;
    size_t columns = 0;
    size_t tokens = 0;

    auto flush = [&]() {
        for (; tokens < width; tokens++) tiAppend(line, 0x29);
        lines.push_back(line);
        line.clear();
        columns = 0;
        tokens = 0;
    };
    auto put = [&](const TiToken &t) {
        tiAppend(line, t.code);
        columns += t.columns;
        tokens++;
    };

    size_t start = 0;
    while (start < paragraph.size()) {
        size_t end = paragraph.find_first_of(" \t", start);
        if (end == std::string::npos) end = paragraph.size();
        const std::vector<TiToken> word = tiTokenize(paragraph.substr(start, end - start));
        start = end + 1;
        if (word.empty()) continue;

        size_t wordColumns = 0;
        for (const TiToken &t : word) wordColumns += t.columns;

        if (tokens > 0) {
            if (columns + 1 + wordColumns <= width) {
                put({0x29, 1});
            } else {
                flush();
            }
        }
        for (const TiToken &t : word) {
            if (columns + t.columns > width) flush();  // word longer than the screen
            put(t);
        }
    }

    if (tokens > 0 || lines.empty()) flush();
    return lines;
}
