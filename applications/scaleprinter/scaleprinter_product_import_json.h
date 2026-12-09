#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "scaleprinter_catalog_json.h"

// Streaming validator for product-catalog imports.
// It validates the complete JSON document and product fields without retaining
// a product object or its name/composition in RAM.
namespace scaleprinter {

static const size_t PRODUCT_CATALOG_IMPORT_MAX_BYTES = 20U * 1024U;

typedef bool (*ProductImportReadByte)(void*, uint8_t&);

class ProductImportJsonReader {
public:
    ProductImportJsonReader(ProductImportReadByte readByte, void* context,
                            size_t length)
        : read_(readByte), context_(context), length_(length), position_(0),
          lookahead_(0), hasLookahead_(false), failed_(false) {}

    bool validate(uint8_t& productCount) {
        productCount = 0;
        whitespace();
        uint8_t c = 0;
        if (!peek(c)) return false;
        bool ok = c == '[' ? productArray(productCount) : wrappedProducts(productCount);
        whitespace();
        return ok && !failed_ && position_ == length_ && !hasLookahead_;
    }

private:
    ProductImportReadByte read_;
    void* context_;
    size_t length_;
    size_t position_;
    uint8_t lookahead_;
    bool hasLookahead_;
    bool failed_;

    bool peek(uint8_t& c) {
        if (hasLookahead_) { c = lookahead_; return true; }
        if (position_ >= length_) return false;
        if (read_ == nullptr || !read_(context_, lookahead_)) {
            failed_ = true;
            return false;
        }
        ++position_;
        hasLookahead_ = true;
        c = lookahead_;
        return true;
    }
    bool get(uint8_t& c) {
        if (!peek(c)) return false;
        hasLookahead_ = false;
        return true;
    }
    void whitespace() {
        uint8_t c = 0;
        while (peek(c) && (c == ' ' || c == '\t' || c == '\r' || c == '\n'))
            get(c);
    }
    bool take(uint8_t expected) {
        whitespace();
        uint8_t c = 0;
        return get(c) && c == expected;
    }
    static int hex(uint8_t c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
    bool unicodeUnit(uint16_t& unit) {
        uint8_t c = 0;
        if (!get(c) || c != '\\' || !get(c) || c != 'u') return false;
        unit = 0;
        for (uint8_t i = 0; i < 4; ++i) {
            if (!get(c)) return false;
            const int digit = hex(c);
            if (digit < 0) return false;
            unit = static_cast<uint16_t>((unit << 4) | digit);
        }
        return true;
    }
    bool string(char* output, size_t capacity, size_t& decodedLength) {
        decodedLength = 0;
        if (capacity && output) output[0] = '\0';
        if (!take('"')) return false;
        while (true) {
            uint8_t c = 0;
            if (!get(c)) return false;
            if (c == '"') {
                if (capacity && output) output[decodedLength] = '\0';
                return true;
            }
            if (c < 0x20) return false;
            uint8_t bytes[4];
            size_t count = 1;
            bytes[0] = c;
            if (c == '\\') {
                if (!get(c)) return false;
                switch (c) {
                    case '"': bytes[0] = '"'; break;
                    case '\\': bytes[0] = '\\'; break;
                    case '/': bytes[0] = '/'; break;
                    case 'b': bytes[0] = '\b'; break;
                    case 'f': bytes[0] = '\f'; break;
                    case 'n': bytes[0] = '\n'; break;
                    case 'r': bytes[0] = '\r'; break;
                    case 't': bytes[0] = '\t'; break;
                    case 'u': {
                        // Rewind the consumed escape prefix into a local decoder path.
                        uint16_t first = 0;
                        if (!unicodeUnitAfterU(first)) return false;
                        uint32_t cp = first;
                        if (first >= 0xD800 && first <= 0xDBFF) {
                            uint16_t second = 0;
                            if (!unicodeUnit(second) || second < 0xDC00 ||
                                second > 0xDFFF) return false;
                            cp = 0x10000UL +
                                ((static_cast<uint32_t>(first - 0xD800) << 10) |
                                 static_cast<uint32_t>(second - 0xDC00));
                        } else if (first >= 0xDC00 && first <= 0xDFFF) return false;
                        if (cp <= 0x7F) bytes[0] = static_cast<uint8_t>(cp);
                        else if (cp <= 0x7FF) {
                            bytes[0] = static_cast<uint8_t>(0xC0 | (cp >> 6));
                            bytes[1] = static_cast<uint8_t>(0x80 | (cp & 0x3F)); count = 2;
                        } else if (cp <= 0xFFFF) {
                            bytes[0] = static_cast<uint8_t>(0xE0 | (cp >> 12));
                            bytes[1] = static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F));
                            bytes[2] = static_cast<uint8_t>(0x80 | (cp & 0x3F)); count = 3;
                        } else {
                            bytes[0] = static_cast<uint8_t>(0xF0 | (cp >> 18));
                            bytes[1] = static_cast<uint8_t>(0x80 | ((cp >> 12) & 0x3F));
                            bytes[2] = static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F));
                            bytes[3] = static_cast<uint8_t>(0x80 | (cp & 0x3F)); count = 4;
                        }
                        break;
                    }
                    default: return false;
                }
            }
            if (capacity && output) {
                if (decodedLength + count >= capacity) return false;
                for (size_t i = 0; i < count; ++i)
                    output[decodedLength + i] = static_cast<char>(bytes[i]);
            }
            decodedLength += count;
        }
    }
    bool unicodeUnitAfterU(uint16_t& unit) {
        unit = 0;
        for (uint8_t i = 0; i < 4; ++i) {
            uint8_t c = 0;
            if (!get(c)) return false;
            const int digit = hex(c);
            if (digit < 0) return false;
            unit = static_cast<uint16_t>((unit << 4) | digit);
        }
        return true;
    }
    bool literal(const char* text) {
        for (size_t i = 0; text[i]; ++i) {
            uint8_t c = 0;
            if (!get(c) || c != static_cast<uint8_t>(text[i])) return false;
        }
        return true;
    }
    bool number(char* output = nullptr, size_t capacity = 0, size_t* length = nullptr) {
        size_t used = 0;
        uint8_t c = 0;
        if (peek(c) && c == '-') { get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = '-'; } ++used; }
        if (!peek(c)) return false;
        if (c == '0') { get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = '0'; } ++used; }
        else {
            if (c < '1' || c > '9') return false;
            do { get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = static_cast<char>(c); } ++used; }
            while (peek(c) && c >= '0' && c <= '9');
        }
        if (peek(c) && c == '.') {
            get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = '.'; } ++used;
            if (!peek(c) || c < '0' || c > '9') return false;
            do { get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = static_cast<char>(c); } ++used; }
            while (peek(c) && c >= '0' && c <= '9');
        }
        if (peek(c) && (c == 'e' || c == 'E')) {
            get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = static_cast<char>(c); } ++used;
            if (peek(c) && (c == '+' || c == '-')) { get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = static_cast<char>(c); } ++used; }
            if (!peek(c) || c < '0' || c > '9') return false;
            do { get(c); if (capacity && output) { if (used + 1 >= capacity) return false; output[used] = static_cast<char>(c); } ++used; }
            while (peek(c) && c >= '0' && c <= '9');
        }
        if (length) *length = used;
        if (capacity && output) { if (used >= capacity) return false; output[used] = '\0'; }
        return true;
    }
    bool skipValue(uint8_t depth = 0) {
        if (depth > 24) return false;
        whitespace();
        uint8_t c = 0;
        if (!peek(c)) return false;
        if (c == '"') { size_t n = 0; return string(nullptr, 0, n); }
        if (c == '{') {
            get(c); whitespace();
            if (peek(c) && c == '}') { get(c); return true; }
            while (true) {
                char key[64]; size_t n = 0;
                if (!string(key, sizeof(key), n) || !take(':') ||
                    !skipValue(static_cast<uint8_t>(depth + 1))) return false;
                whitespace();
                if (!get(c)) return false;
                if (c == '}') return true;
                if (c != ',') return false;
            }
        }
        if (c == '[') {
            get(c); whitespace();
            if (peek(c) && c == ']') { get(c); return true; }
            while (true) {
                if (!skipValue(static_cast<uint8_t>(depth + 1))) return false;
                whitespace();
                if (!get(c)) return false;
                if (c == ']') return true;
                if (c != ',') return false;
            }
        }
        if (c == 't') return literal("true");
        if (c == 'f') return literal("false");
        if (c == 'n') return literal("null");
        return number();
    }
    bool productObject() {
        if (!take('{')) return false;
        bool haveId = false, haveName = false, haveCode = false;
        bool haveComposition = false, havePrice = false;
        char id[64] = {}, code[32] = {}, price[32] = {};
        whitespace();
        uint8_t c = 0;
        if (peek(c) && c == '}') return false;
        while (true) {
            char key[64]; size_t keyLength = 0;
            if (!string(key, sizeof(key), keyLength) || !take(':')) return false;
            whitespace();
            if (strcmp(key, "id") == 0) {
                size_t n = 0;
                if (haveId || !string(id, sizeof(id), n) || n == 0) return false;
                haveId = true;
            } else if (strcmp(key, "name") == 0) {
                size_t n = 0;
                if (haveName || !string(nullptr, 0, n) || n == 0) return false;
                haveName = true;
            } else if (strcmp(key, "composition") == 0) {
                size_t n = 0;
                if (haveComposition || !string(nullptr, 0, n)) return false;
                haveComposition = true;
            } else if (strcmp(key, "productCode") == 0) {
                size_t n = 0;
                if (haveCode || !string(code, sizeof(code), n) || n != 6) return false;
                haveCode = true;
            } else if (strcmp(key, "pricePerKg") == 0) {
                if (havePrice) return false;
                if (peek(c) && c == '"') {
                    size_t n = 0;
                    if (!string(price, sizeof(price), n)) return false;
                } else if (peek(c) && c == 'n') {
                    if (!literal("null")) return false;
                } else {
                    size_t n = 0;
                    if (!number(price, sizeof(price), &n)) return false;
                }
                havePrice = true;
            } else if (!skipValue()) return false;
            whitespace();
            if (!get(c)) return false;
            if (c == '}') break;
            if (c != ',') return false;
        }
        if (!haveId || !haveName || !haveCode) return false;
        for (uint8_t i = 0; i < 6; ++i)
            if (code[i] < '0' || code[i] > '9') return false;
        return catalogPriceValid(price);
    }
    bool productArray(uint8_t& count) {
        if (!take('[')) return false;
        whitespace();
        uint8_t c = 0;
        if (peek(c) && c == ']') { get(c); return true; }
        while (true) {
            if (count >= 50 || !productObject()) return false;
            ++count;
            whitespace();
            if (!get(c)) return false;
            if (c == ']') return true;
            if (c != ',') return false;
        }
    }
    bool wrappedProducts(uint8_t& count) {
        if (!take('{')) return false;
        bool found = false;
        whitespace();
        uint8_t c = 0;
        if (peek(c) && c == '}') return false;
        while (true) {
            char key[64]; size_t n = 0;
            if (!string(key, sizeof(key), n) || !take(':')) return false;
            if (strcmp(key, "products") == 0) {
                if (found || !productArray(count)) return false;
                found = true;
            } else if (!skipValue()) return false;
            whitespace();
            if (!get(c)) return false;
            if (c == '}') break;
            if (c != ',') return false;
        }
        return found;
    }
};

inline bool validateProductCatalogImport(ProductImportReadByte readByte,
                                         void* context, size_t length,
                                         uint8_t& count) {
    if (length == 0 || length > PRODUCT_CATALOG_IMPORT_MAX_BYTES) {
        count = 0;
        return false;
    }
    ProductImportJsonReader parser(readByte, context, length);
    return parser.validate(count);
}

} // namespace scaleprinter
