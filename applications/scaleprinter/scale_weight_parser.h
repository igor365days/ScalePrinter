#pragma once

#include <stddef.h>
#include <stdint.h>

namespace scaleprinter {

enum class ParserId : unsigned char {
    PRII,
    DBH,
    DBIIE,
    HDI,
    SW
};

// Match the historical ScalePrinter decimal grammar without heap allocation.
inline bool parseDecimal(const char* data, size_t length, float& weightKg)
{
    if (data == nullptr) return false;

    size_t first = 0;
    while (first < length &&
           (data[first] == ' ' || data[first] == '\t' ||
            data[first] == '\r' || data[first] == '\n')) {
        ++first;
    }

    while (length > first &&
           (data[length - 1] == ' ' || data[length - 1] == '\t' ||
            data[length - 1] == '\r' || data[length - 1] == '\n')) {
        --length;
    }

    if (first == length) return false;

    bool hasDigit = false;
    bool hasDot = false;
    for (size_t i = first; i < length; ++i) {
        const char c = data[i];
        if (c >= '0' && c <= '9') {
            hasDigit = true;
        } else if (c == '.' && !hasDot) {
            hasDot = true;
        } else if (c == '-' && i == first) {
            // The historical text-line parser accepts a leading minus.
        } else {
            return false;
        }
    }

    if (!hasDigit) return false;

    float value = 0.0f;
    bool negative = false;
    size_t i = first;
    if (data[i] == '-') {
        negative = true;
        ++i;
    }

    float fractionScale = 0.1f;
    bool fractional = false;
    for (; i < length; ++i) {
        const char c = data[i];
        if (c == '.') {
            fractional = true;
            continue;
        }

        const unsigned digit = static_cast<unsigned>(c - '0');
        if (!fractional) {
            value = value * 10.0f + static_cast<float>(digit);
        } else {
            value += static_cast<float>(digit) * fractionScale;
            fractionScale *= 0.1f;
        }
    }

    weightKg = negative ? -value : value;
    return true;
}

inline bool findToken(const char* data, size_t length,
                      const char* token, size_t tokenLength,
                      size_t from, size_t& position)
{
    if (data == nullptr || token == nullptr || tokenLength == 0 ||
        from > length || tokenLength > length - from) {
        return false;
    }

    for (size_t i = from; i <= length - tokenLength; ++i) {
        size_t j = 0;
        while (j < tokenLength && data[i + j] == token[j]) ++j;
        if (j == tokenLength) {
            position = i;
            return true;
        }
    }
    return false;
}

inline bool parserPRII(const char* line, size_t length, float& weightKg)
{
    size_t kg = 0;
    if (!findToken(line, length, "kg", 2, 0, kg)) return false;
    return parseDecimal(line, kg, weightKg);
}

inline bool parserDBH(const char* line, size_t length, float& weightKg)
{
    size_t marker = 0;
    if (!findToken(line, length, "Weight :", 8, 0, marker)) return false;

    const size_t valueStart = marker + 8;
    size_t kg = 0;
    if (!findToken(line, length, "kg", 2, valueStart, kg)) return false;
    return parseDecimal(line + valueStart, kg - valueStart, weightKg);
}

inline bool parserDBIIE(const char* line, size_t length, float& weightKg)
{
    size_t marker = 0;
    if (!findToken(line, length, "Weight :", 8, 0, marker)) return false;

    const size_t valueStart = marker + 8;
    size_t kg = 0;
    if (!findToken(line, length, "kg", 2, valueStart, kg)) return false;
    return parseDecimal(line + valueStart, kg - valueStart, weightKg);
}

inline bool parserHDI(const char* line, size_t length, float& weightKg)
{
    size_t kg = 0;
    if (!findToken(line, length, "kg", 2, 0, kg)) return false;
    return parseDecimal(line, kg, weightKg);
}

inline bool parserSW(const char* line, size_t length, float& weightKg)
{
    size_t kg = 0;
    if (!findToken(line, length, "kg", 2, 0, kg)) return false;
    return parseDecimal(line, kg, weightKg);
}

inline bool parsePRIIRequestFrame(const uint8_t* frame, size_t length,
                                  float& weightKg, char& status)
{
    if (frame == nullptr || length != 15) return false;
    if (frame[0] != 0x01 || frame[1] != 0x02 ||
        frame[13] != 0x03 || frame[14] != 0x04) return false;
    if (frame[2] != 'S' && frame[2] != 'U') return false;
    if (frame[10] != 'k' || frame[11] != 'g') return false;

    // The seven-byte ASCII field may contain a leading minus sign.
    // Spaces are padding; comma and dot are accepted decimal separators.
    char numberText[7];
    bool hasDigit = false;
    bool hasSeparator = false;
    bool hasSign = false;
    for (size_t i = 0; i < sizeof(numberText); ++i) {
        const uint8_t c = frame[3 + i];
        if (c == ',') {
            if (hasSeparator) return false;
            hasSeparator = true;
            numberText[i] = '.';
        } else if (c == '.') {
            if (hasSeparator) return false;
            hasSeparator = true;
            numberText[i] = '.';
        } else if (c >= '0' && c <= '9') {
            hasDigit = true;
            numberText[i] = static_cast<char>(c);
        } else if (c == ' ' || (c == '-' && !hasSign && !hasDigit &&
                                  !hasSeparator)) {
            if (c == '-') hasSign = true;
            numberText[i] = static_cast<char>(c);
        } else {
            return false;
        }
    }

    if (!hasDigit) return false;

    float parsed = 0.0f;
    if (!parseDecimal(numberText, sizeof(numberText), parsed)) return false;
    if (parsed < -9999.999f || parsed > 9999.999f) return false;

    weightKg = parsed;
    status = static_cast<char>(frame[2]);
    return true;
}

inline bool parseWeight(ParserId parser, const char* line,
                        size_t length, float& weightKg)
{
    switch (parser) {
        case ParserId::PRII: return parserPRII(line, length, weightKg);
        case ParserId::DBH: return parserDBH(line, length, weightKg);
        case ParserId::DBIIE: return parserDBIIE(line, length, weightKg);
        case ParserId::HDI: return parserHDI(line, length, weightKg);
        case ParserId::SW: return parserSW(line, length, weightKg);
        default: return false;
    }
}

} // namespace scaleprinter
