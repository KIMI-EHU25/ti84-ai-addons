// Host-side tests for the calculator text encoder.
// Build/run: bash tests/host/run.sh
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

#include "ti_text.h"

static std::string bytes(std::initializer_list<int> list) {
    std::string out;
    for (int b : list) out += static_cast<char>(b);
    return out;
}

static void test_letters_keep_their_case() {
    assert(tiEncode("AZ09") == bytes({0x41, 0x5A, 0x30, 0x39}));
    assert(tiEncode("ak") == bytes({0xBB, 0xB0, 0xBB, 0xBA}));
    assert(tiEncode("lz") == bytes({0xBB, 0xBC, 0xBB, 0xCA}));  // 0xBBBB is not a letter
    assert(tiEncode("fnInt(") ==
           bytes({0xBB, 0xB5, 0xBB, 0xBE, 0x49, 0xBB, 0xBE, 0xBB, 0xC4, 0x10}));
}

static void test_math_symbols_become_calculator_tokens() {
    assert(tiEncode("sqrt(2)") == bytes({0xBC, 0x32, 0x11}));
    assert(tiEncode("pi") == bytes({0xAC}));
    assert(tiEncode("2pi") == bytes({0x32, 0xAC}));
    assert(tiEncode("X^2") == bytes({0x58, 0x0D}));
    assert(tiEncode("X^3") == bytes({0x58, 0x0F}));
    assert(tiEncode("<=>=!=") == bytes({0x6D, 0x6E, 0x6F}));
    assert(tiEncode("->") == bytes({0x04}));
}

static void test_lookalikes_are_not_replaced() {
    // "pi" inside a word stays two letters.
    assert(tiEncode("pin").size() == 6);
    assert(tiEncode("api").size() == 6);
    // Longer exponents must not turn into the squared sign.
    assert(tiEncode("X^25") == bytes({0x58, 0xF0, 0x32, 0x35}));
    assert(tiEncode("X^2.5") == bytes({0x58, 0xF0, 0x32, 0x3A, 0x35}));
}

static void test_unicode_math_from_the_model() {
    assert(tiEncode("\xE2\x88\x9A(2)") == bytes({0xBC, 0x32, 0x11}));      // √(2)
    assert(tiEncode("\xE2\x88\x9A""2") == bytes({0xBC, 0x32, 0x11}));      // √2 -> √(2)
    assert(tiEncode("\xCF\x80") == bytes({0xAC}));
    assert(tiEncode("\xCE\xBB=1/\xCE\xBC") == bytes({0xBB, 0xA5, 0x6A, 0x31, 0x83, 0xBB, 0xA6}));  // λ=1/μ
    assert(tiEncode("\xCF\x83\xCE\xA3") == bytes({0xBB, 0xCB, 0xBB, 0xA9}));  // σΣ
    assert(tiEncode("2\xCE\xA6(1)") == bytes({0x32, 0x50, 0xBB, 0xB7, 0xBB, 0xB8, 0x10, 0x31, 0x11}));  // 2Φ(1) -> 2Phi(1)
    assert(tiEncode("\xCF\x86") == bytes({0x50, 0xBB, 0xB7, 0xBB, 0xB8}));  // φ -> Phi
    assert(tiWrap("\xCE\xBB\xCE\xBB", 16).size() == 1);                         // π
    assert(tiEncode("X\xC2\xB2") == bytes({0x58, 0x0D}));                  // X²
    assert(tiEncode("\xE2\x89\xA4\xE2\x89\xA5\xE2\x89\xA0") == bytes({0x6D, 0x6E, 0x6F}));
    assert(tiEncode("\xE2\x88\x92\xC3\x97") == bytes({0x71, 0x82}));       // − ×
}

static void test_punctuation_and_unknown_characters() {
    assert(tiEncode("A: B") == bytes({0x41, 0x3E, 0x29, 0x42}));
    assert(tiEncode("%_") == bytes({0xBB, 0xDA, 0xBB, 0xD9}));
    assert(tiEncode("A\x01\xE4\xB8\xADZ") == bytes({0x41, 0x5A}));  // control + CJK dropped
}

// Screen rows are cut by the calculator with sub(Str,1,16): every line must be exactly
// 16 tokens, and its visible part must fit in 16 columns.
static void test_lines_are_16_tokens_and_fit_the_screen() {
    const std::vector<std::string> lines =
        tiWrap("fnInt(X*Y,Y,0,1) <= sqrt(2)+pi and a very long sentence here", 16);
    assert(!lines.empty());
    for (const std::string &line : lines) {
        assert(tiTokenCount(line) == 16);
        std::string visible = tiToAscii(line);
        while (!visible.empty() && visible.back() == ' ') visible.pop_back();
        assert(visible.size() <= 16);
    }
}

static void test_wrapping_counts_what_is_drawn() {
    // sqrt( is one token but draws as two characters, so 14 more still fit.
    const std::vector<std::string> a = tiWrap("sqrt(1234567890123)", 16);
    assert(a.size() == 1);
    assert(tiTokenCount(a[0]) == 16);

    // Words move to the next line whole.
    const std::vector<std::string> b = tiWrap("Answer is 24 square units", 16);
    assert(b.size() == 2);
    assert(tiToAscii(b[0]) == "Answer is 24    ");
    assert(tiToAscii(b[1]) == "square units    ");

    // A word longer than the screen is split.
    const std::vector<std::string> c = tiWrap("12345678901234567890", 16);
    assert(c.size() == 2);
    assert(tiToAscii(c[0]) == "1234567890123456");

    // Empty paragraph gives one blank line.
    const std::vector<std::string> d = tiWrap("", 16);
    assert(d.size() == 1);
    assert(d[0] == tiEncode(std::string(16, ' ')));
}

int main() {
    test_letters_keep_their_case();
    test_math_symbols_become_calculator_tokens();
    test_lookalikes_are_not_replaced();
    test_unicode_math_from_the_model();
    test_punctuation_and_unknown_characters();
    test_lines_are_16_tokens_and_fit_the_screen();
    test_wrapping_counts_what_is_drawn();
    puts("test_ti_text: PASS");
    return 0;
}
