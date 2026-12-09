#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace scaleprinter {

// Fits both maximum stored UTF-8 product fields after CP1251 conversion plus print fields.
static const size_t PRINT_COMMAND_CAPACITY = 3072;

struct PrintCommandInput
{
    const char* productName;
    const char* weightKg;
    const char* composition;
    const char* pricePerKg;
    const char* productCode;
    const char* weightLabel;
    const char* weightUnit;
    const char* compositionLabel;
    const char* priceLabel;
    const char* sumLabel;
    const char* currencyUnit;
};

inline bool appendPrintBytes(char* out, size_t capacity, size_t& used,
                             const char* bytes, size_t length)
{
    if (out == nullptr || bytes == nullptr || used >= capacity ||
        length >= capacity - used) return false;
    memcpy(out + used, bytes, length);
    used += length;
    out[used] = '\0';
    return true;
}

// Converts UTF-8 text to Windows-1251 directly into the final command buffer.
// Unsupported or malformed UTF-8 is rejected; no temporary String is created.
inline bool appendCp1251(char* out, size_t capacity, size_t& used,
                         const char* input)
{
    if (input == nullptr) return false;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(input);
    while (*p) {
        uint32_t code = 0;
        if (*p < 0x80) {
            code = *p++;
        } else if ((*p & 0xE0) == 0xC0 && p[1] != 0 && (p[1] & 0xC0) == 0x80) {
            code = (static_cast<uint32_t>(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
            p += 2;
        } else if ((*p & 0xF0) == 0xE0 && p[1] != 0 && p[2] != 0 &&
                   (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
            code = (static_cast<uint32_t>(p[0] & 0x0F) << 12) |
                   (static_cast<uint32_t>(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
            p += 3;
        } else {
            return false;
        }

        uint8_t encoded = 0;
        if (code <= 0x7F) encoded = static_cast<uint8_t>(code);
        else if (code == 0x0401) encoded = 0xA8;
        else if (code == 0x0451) encoded = 0xB8;
        else if (code == 0x0404) encoded = 0xAA;
        else if (code == 0x0454) encoded = 0xBA;
        else if (code == 0x0406) encoded = 0xB2;
        else if (code == 0x0456) encoded = 0xB3;
        else if (code == 0x0407) encoded = 0xAF;
        else if (code == 0x0457) encoded = 0xBF;
        else if (code == 0x0490) encoded = 0xA5;
        else if (code == 0x0491) encoded = 0xB4;
        else if (code >= 0x0410 && code <= 0x042F)
            encoded = static_cast<uint8_t>(0xC0 + code - 0x0410);
        else if (code >= 0x0430 && code <= 0x044F)
            encoded = static_cast<uint8_t>(0xE0 + code - 0x0430);
        else if (code == 0x2018 || code == 0x2019) encoded = '\'';
        else if (code >= 0x2010 && code <= 0x2013) encoded = '-';
        else return false;

        const char byte = static_cast<char>(encoded);
        if (!appendPrintBytes(out, capacity, used, &byte, 1)) return false;
    }
    return true;
}

inline bool parsePrintWeight(const char* text, uint32_t& tenThousandthsKg)
{
    if (text == nullptr || *text == '\0') return false;
    uint32_t whole = 0, fraction = 0;
    uint8_t decimals = 0;
    bool separator = false, digit = false;
    for (const char* p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') {
            digit = true;
            if (!separator) {
                whole = whole * 10 + static_cast<uint8_t>(*p - '0');
                if (whole > 9999) return false;
            } else {
                if (decimals >= 4) return false;
                fraction = fraction * 10 + static_cast<uint8_t>(*p - '0');
                ++decimals;
            }
        } else if ((*p == '.' || *p == ',') && !separator) {
            separator = true;
        } else return false;
    }
    if (!digit) return false;
    while (decimals++ < 4) fraction *= 10;
    tenThousandthsKg = whole * 10000UL + fraction;
    return tenThousandthsKg <= 99999999UL;
}

inline bool appendFormatted(char* out, size_t capacity, size_t& used,
                            const char* format, double value)
{
    char temp[24];
    const int count = snprintf(temp, sizeof(temp), format, value);
    return count > 0 && static_cast<size_t>(count) < sizeof(temp) &&
           appendPrintBytes(out, capacity, used, temp, static_cast<size_t>(count));
}

inline bool buildPrintCommand(const PrintCommandInput& in,
                              char* out, size_t capacity, size_t& length,
                              char barcode[14])
{
    length = 0;
    if (out == nullptr || capacity == 0 || barcode == nullptr) return false;
    out[0] = '\0';
    if (in.productName == nullptr || in.weightKg == nullptr ||
        in.composition == nullptr || in.pricePerKg == nullptr ||
        in.productCode == nullptr || in.weightLabel == nullptr ||
        in.weightUnit == nullptr || in.compositionLabel == nullptr ||
        in.priceLabel == nullptr || in.currencyUnit == nullptr)
        return false;

    uint32_t tenThousandthsKg = 0;
    if (!parsePrintWeight(in.weightKg, tenThousandthsKg) ||
        tenThousandthsKg > 99990UL || strlen(in.productCode) != 6)
        return false;
    const uint16_t grams = static_cast<uint16_t>(
        (tenThousandthsKg + 5UL) / 10UL);
    for (uint8_t i = 0; i < 6; ++i)
        if (in.productCode[i] < '0' || in.productCode[i] > '9') return false;

    char digits[13] = {'2','2'};
    memcpy(digits + 2, in.productCode, 6);
    digits[8] = static_cast<char>('0' + (grams / 1000));
    digits[9] = static_cast<char>('0' + ((grams / 100) % 10));
    digits[10] = static_cast<char>('0' + ((grams / 10) % 10));
    digits[11] = static_cast<char>('0' + (grams % 10));
    uint16_t sum = 0;
    for (uint8_t i = 0; i < 12; ++i) {
        const uint8_t d = static_cast<uint8_t>(digits[i] - '0');
        sum += (i & 1) ? d * 3 : d;
    }
    digits[12] = static_cast<char>('0' + ((10 - sum % 10) % 10));
    memcpy(barcode, digits, sizeof(digits));
    barcode[13] = '\0';

    // Preserve the operator/scale precision from the input. The legacy
    // scale stream supplies three decimals; manual entry may supply four.
    // Only normalize the decimal separator for the printer text.
    char normalizedWeight[16];
    size_t normalizedWeightLength = 0;
    for (const char* p = in.weightKg; *p; ++p) {
        if (normalizedWeightLength + 1 >= sizeof(normalizedWeight)) return false;
        normalizedWeight[normalizedWeightLength++] = (*p == ',') ? '.' : *p;
    }
    normalizedWeight[normalizedWeightLength] = '\0';
    char weightText[40];
    const int weightCount = snprintf(weightText, sizeof(weightText),
        "%s %s %s", in.weightLabel, normalizedWeight, in.weightUnit);
    if (weightCount <= 0 || static_cast<size_t>(weightCount) >= sizeof(weightText))
        return false;
    char priceText[96];
    const int priceTextCount = snprintf(priceText, sizeof(priceText), "%s %s %s",
                                        in.priceLabel, in.pricePerKg,
                                        in.currencyUnit);
    if (priceTextCount <= 0 ||
        static_cast<size_t>(priceTextCount) >= sizeof(priceText))
        return false;

    char normalizedPrice[32];
    size_t pi = 0;
    for (const char* p = in.pricePerKg; *p; ++p) {
        if (pi + 1 >= sizeof(normalizedPrice)) return false;
        normalizedPrice[pi++] = (*p == ',') ? '.' : *p;
    }
    normalizedPrice[pi] = '\0';
    char sumText[96];
    if (pi == 0) {
        // ScalePrinter v0.8 printed a blank sum when price was not configured.
        const int sumCount = snprintf(sumText, sizeof(sumText), "%s", in.currencyUnit);
        if (sumCount <= 0 || static_cast<size_t>(sumCount) >= sizeof(sumText))
            return false;
    } else {
        char* end = nullptr;
        const double price = strtod(normalizedPrice, &end);
        if (end == normalizedPrice || *end != '\0' || price < 0.0)
            return false;
        const double total = price * (static_cast<double>(tenThousandthsKg) / 10000.0);
        const int sumCount = snprintf(sumText, sizeof(sumText), "%.2f %s",
                                      total, in.currencyUnit);
        if (sumCount <= 0 || static_cast<size_t>(sumCount) >= sizeof(sumText))
            return false;
    }

    const char* prefix = "^XA^XFE:PRODUCT_NAME.ZPL^FS^FN1^FD";
    if (!appendPrintBytes(out, capacity, length, prefix, strlen(prefix)) ||
        !appendCp1251(out, capacity, length, in.productName) ||
        !appendPrintBytes(out, capacity, length, "^FS^XFE:WORKING.ZPL^FS^FN3^FD", 29) ||
        !appendCp1251(out, capacity, length, in.compositionLabel) ||
        !appendPrintBytes(out, capacity, length, " ", 1) ||
        !appendCp1251(out, capacity, length, in.composition) ||
        !appendPrintBytes(out, capacity, length, "^FS^FN2^FD", 10) ||
        !appendCp1251(out, capacity, length, weightText) ||
        !appendPrintBytes(out, capacity, length, "^FS^FN4^FD", 10) ||
        !appendCp1251(out, capacity, length, priceText) ||
        !appendPrintBytes(out, capacity, length, "^FS^FN5^FD", 10) ||
        !appendCp1251(out, capacity, length, in.sumLabel) ||
        !appendPrintBytes(out, capacity, length, " ", 1) ||
        !appendCp1251(out, capacity, length, sumText) ||
        !appendPrintBytes(out, capacity, length, "^FS^FN6^FD", 10) ||
        !appendPrintBytes(out, capacity, length, digits, 12) ||
        !appendPrintBytes(out, capacity, length, "^FS^XZ", 6))
        return false;
    return true;
}

} // namespace scaleprinter
