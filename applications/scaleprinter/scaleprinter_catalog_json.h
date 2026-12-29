#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

// Bounded JSON reader for the legacy ScalePrinter catalogs.
// It deliberately keeps only one record in RAM; callers decide whether to
// retain, render, or otherwise consume each record.
namespace scaleprinter {

static const size_t CATALOG_OBJECT_CAPACITY = 2560;
static const size_t CATALOG_TEXT_CAPACITY = 256;
// Product text is retained in full up to these explicit UTF-8 byte limits.
static const size_t CATALOG_PRODUCT_NAME_CAPACITY = 512;
static const size_t CATALOG_PRODUCT_COMPOSITION_CAPACITY = 1536;
static const size_t CATALOG_ID_CAPACITY = 64;
static const size_t CATALOG_FILE_CAPACITY = 64;
static const uint8_t CATALOG_MAX_PRODUCTS = 50;
static const uint8_t CATALOG_MAX_TEMPLATES = 10;

// One APPLICATION worker parses catalogs sequentially. Keep the bounded JSON
// object workspace in BSS rather than consuming 2 KiB of the worker stack.
// The parser is intentionally non-reentrant; catalog access is COMMON-serialized.
static char catalogObjectBuffer[CATALOG_OBJECT_CAPACITY];

struct ProductRecord {
    char id[CATALOG_ID_CAPACITY];
    char name[CATALOG_PRODUCT_NAME_CAPACITY];
    char composition[CATALOG_PRODUCT_COMPOSITION_CAPACITY];
    char pricePerKg[32];
    char productCode[32];
};

// Reuse one bounded product record in BSS: the parser is non-reentrant and
// APPLICATION serializes catalog reads. This avoids a 1152-byte worker-stack
// allocation for every parsed product.
static ProductRecord catalogProductRecord = {};

struct TemplateRecord {
    char id[CATALOG_ID_CAPACITY];
    char name[CATALOG_TEXT_CAPACITY];
    char description[CATALOG_TEXT_CAPACITY];
    int32_t width;
    int32_t height;
    char file[CATALOG_FILE_CAPACITY];
    char preview[CATALOG_FILE_CAPACITY];
    char manifest[CATALOG_FILE_CAPACITY];
};

typedef bool (*ProductRecordHandler)(const ProductRecord&, void*);
typedef bool (*TemplateRecordHandler)(const TemplateRecord&, void*);

typedef bool (*CatalogReadByte)(void* context, uint8_t& value);

inline bool catalogSixDigitCodeValid(const char* value)
{
    if (value == nullptr || strlen(value) != 6) return false;
    for (uint8_t i = 0; i < 6; ++i)
        if (value[i] < '0' || value[i] > '9') return false;
    return true;
}

inline bool catalogPriceValid(const char* value)
{
    if (value == nullptr || value[0] == '\0') return true;
    bool digit = false, separator = false;
    uint8_t fractional = 0;
    for (const char* p = value; *p; ++p) {
        if (*p >= '0' && *p <= '9') {
            digit = true;
            if (separator && ++fractional > 2) return false;
        } else if ((*p == '.' || *p == ',') && !separator) {
            separator = true;
        } else return false;
    }
    return digit && (!separator || fractional > 0);
}

// Normalize only the duplicate suffix added by browsers: "name (3).ext".
inline bool catalogCanonicalAssetName(const char* source, char* destination,
                                      size_t capacity)
{
    if (source == nullptr || destination == nullptr || capacity == 0) return false;
    const size_t length = strlen(source);
    if (length == 0 || length >= capacity) return false;
    memcpy(destination, source, length + 1);
    char* extension = strrchr(destination, '.');
    if (extension == nullptr || extension == destination || extension[-1] != ')')
        return true;
    char* closeParen = extension - 1;
    if (*closeParen != ')') return true;
    char* digits = closeParen;
    while (digits > destination && digits[-1] >= '0' && digits[-1] <= '9')
        --digits;
    if (digits == closeParen || digits == destination || digits[-1] != '(')
        return true;
    char* openParen = digits - 1;
    if (openParen == destination || openParen[-1] != ' ')
        return true;
    memmove(openParen - 1, extension, strlen(extension) + 1);
    return true;
}

inline bool catalogManifestNameValid(const char* value)
{
    if(value==nullptr||value[0]=='\\0')return false;
    const size_t length=strlen(value);
    if(length>63)return false;
    for(size_t i=0;i<length;++i){
        const unsigned char c=static_cast<unsigned char>(value[i]);
        if(c<0x20||c==0x7f||c=='/'||c=='\\\\')return false;
    }
    const char* extension=strrchr(value,'.');
    return extension!=nullptr&&strcasecmp(extension,".json")==0;
}

inline bool catalogAssetNameValid(const char* value, bool imageOnly)
{
    if (value == nullptr || value[0] == '\0') return !imageOnly;
    const size_t length = strlen(value);
    if (length > 63 || (length == 1 && value[0] == '.') || (length == 2 && value[0] == '.' && value[1] == '.'))
        return false;
    for (size_t i = 0; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        // Preserve user-provided UTF-8 names while preventing path traversal
        // and filesystem separators. Extension validation remains mandatory.
        if (c < 0x20 || c == 0x7f || c == '/' || c == '\\')
            return false;
    }
    const char* extension = strrchr(value, '.');
    if (extension == nullptr) return false;
    if (imageOnly)
        return strcasecmp(extension, ".png") == 0 ||
               strcasecmp(extension, ".jpg") == 0 ||
               strcasecmp(extension, ".jpeg") == 0 ||
               strcasecmp(extension, ".svg") == 0;
    return strcasecmp(extension, ".zpl") == 0;
}

class CatalogJsonReader {
public:
    CatalogJsonReader(CatalogReadByte reader, void* context, size_t length)
        : reader_(reader), context_(context), length_(length), consumed_(0),
          lookahead_(0), hasLookahead_(false), ioError_(false), arrayClosed_(false), wrappedRoot_(false), object_(catalogObjectBuffer) {}

    bool products(ProductRecordHandler handler, void* context, uint8_t& count) {
        count = 0;
        if (!handler || !beginArrayWithWrapper("products")) return false;
        ws();
        uint8_t c;
        if (peek(c) && c == ']') { get(c); arrayClosed_ = true; return finish(); }
        while (true) {
            if (count >= CATALOG_MAX_PRODUCTS || !readObject()) return false;
            ProductRecord& record = catalogProductRecord;
            memset(&record, 0, sizeof(record));
            if (!stringField("id", record.id, sizeof(record.id), true) ||
                !stringField("name", record.name, sizeof(record.name), true) ||
                !stringField("composition", record.composition, sizeof(record.composition), false, true) ||
                !valueField("pricePerKg", record.pricePerKg, sizeof(record.pricePerKg)) ||
                !stringField("productCode", record.productCode, sizeof(record.productCode), true))
                return false;
            if (!record.id[0] || !record.name[0] ||
                !catalogSixDigitCodeValid(record.productCode) ||
                !catalogPriceValid(record.pricePerKg)) return false;
            if (!handler(record, context)) return false;
            ++count;
            if (!nextObjectOrEnd()) return finish();
        }
    }

    bool templates(TemplateRecordHandler handler, void* context, uint8_t& count) {
        count = 0;
        if (!handler || !beginArrayWithWrapper("templates")) return false;
        ws();
        uint8_t c;
        if (peek(c) && c == ']') { get(c); arrayClosed_ = true; return finish(); }
        while (true) {
            if (count >= CATALOG_MAX_TEMPLATES || !readObject()) return false;
            TemplateRecord record{};
            if (!stringField("id", record.id, sizeof(record.id), true) ||
                !stringField("name", record.name, sizeof(record.name), true) ||
                !stringField("description", record.description, sizeof(record.description)) ||
                !integerField("width", record.width) ||
                !integerField("height", record.height) ||
                !stringField("file", record.file, sizeof(record.file), true) ||
                !stringField("preview", record.preview, sizeof(record.preview)) ||
                !stringField("manifest", record.manifest, sizeof(record.manifest)))
                return false;

            // Asset uploads canonicalize browser duplicate suffixes such as
            // "label (3).zpl". Apply the same rule to catalog references so
            // both upload orders resolve to the exact stored LittleFS name.
            char canonicalAsset[CATALOG_FILE_CAPACITY];
            if (!catalogCanonicalAssetName(record.file, canonicalAsset,
                                           sizeof(canonicalAsset)))
                return false;
            memcpy(record.file, canonicalAsset, strlen(canonicalAsset) + 1);
            if (record.preview[0]) {
                if (!catalogCanonicalAssetName(record.preview, canonicalAsset,
                                                sizeof(canonicalAsset)))
                    return false;
                memcpy(record.preview, canonicalAsset,
                       strlen(canonicalAsset) + 1);
            }

            if (!record.id[0] || !record.name[0] || record.width <= 0 ||
                record.width > 999 || record.height <= 0 || record.height > 999 ||
                !catalogAssetNameValid(record.file, false) ||
                (record.preview[0] && !catalogAssetNameValid(record.preview, true)) ||
                (record.manifest[0] && !catalogManifestNameValid(record.manifest)))
                return false;
            if (!handler(record, context)) return false;
            ++count;
            if (!nextObjectOrEnd()) return finish();
        }
    }

private:
    CatalogReadByte reader_;
    void* context_;
    size_t length_;
    size_t consumed_;
    uint8_t lookahead_;
    bool hasLookahead_;
    bool ioError_;
    bool arrayClosed_;
    bool wrappedRoot_;
    char* object_;

    bool peek(uint8_t& value) {
        if (hasLookahead_) { value = lookahead_; return true; }
        if (consumed_ >= length_) return false;
        if (reader_ == nullptr || !reader_(context_, lookahead_)) {
            ioError_ = true;
            return false;
        }
        ++consumed_;
        hasLookahead_ = true;
        value = lookahead_;
        return true;
    }

    bool get(uint8_t& value) {
        if (!peek(value)) return false;
        hasLookahead_ = false;
        return true;
    }

    void ws() {
        uint8_t c;
        while (peek(c) && (c == ' ' || c == '\t' || c == '\r' || c == '\n'))
            get(c);
    }

    bool take(uint8_t expected) {
        ws();
        uint8_t actual;
        return get(actual) && actual == expected;
    }

    bool readStringToken(char* output, size_t capacity)
    {
        if (capacity == 0 || !take('"')) return false;
        size_t used = 0;
        uint8_t c;
        while (get(c)) {
            if (c == '"') {
                output[used] = '\0';
                return true;
            }
            if (c == '\\') {
                if (!get(c)) return false;
                if (c == 'n') c = '\n';
                else if (c == 'r') c = '\r';
                else if (c == 't') c = '\t';
                else if (c != '"' && c != '\\' && c != '/') return false;
            }
            if (used + 1 >= capacity) return false;
            output[used++] = static_cast<char>(c);
        }
        return false;
    }

    bool skipValue()
    {
        ws();
        uint8_t first;
        if (!peek(first)) return false;
        if (first == '"') {
            // Metadata strings are skipped without retaining their contents.
            if (!take('"')) return false;
            bool escaped = false;
            while (get(first)) {
                if (escaped) escaped = false;
                else if (first == '\\') escaped = true;
                else if (first == '"') return true;
            }
            return false;
        }
        if (first == '{' || first == '[') {
            char closing[32];
            uint8_t depth = 0;
            bool quoted = false, escaped = false;
            do {
                if (!get(first)) return false;
                if (quoted) {
                    if (escaped) escaped = false;
                    else if (first == '\\') escaped = true;
                    else if (first == '"') quoted = false;
                } else if (first == '"') quoted = true;
                else if (first == '{' || first == '[') {
                    if (depth >= sizeof(closing)) return false;
                    closing[depth++] = first == '{' ? '}' : ']';
                } else if (first == '}' || first == ']') {
                    if (depth == 0 || closing[depth - 1] != static_cast<char>(first))
                        return false;
                    --depth;
                }
            } while (depth != 0);
            return true;
        }
        while (get(first)) {
            if (first == ',' || first == '}' || first == ']') {
                hasLookahead_ = true;
                lookahead_ = first;
                return true;
            }
        }
        return true;
    }

    bool beginArrayWithWrapper(const char* wrapperKey)
    {
        ws();
        uint8_t first;
        if (!peek(first)) return false;
        if (first == '[') return take('[');
        if (first != '{' || wrapperKey == nullptr) return false;
        if (!take('{')) return false;
        while (true) {
            ws();
            char key[32];
            if (!readStringToken(key, sizeof(key)) || !take(':')) return false;
            if (strcmp(key, wrapperKey) == 0) {
                if (!take('[')) return false;
                wrappedRoot_ = true;
                return true;
            }
            if (!skipValue()) return false;
            ws();
            if (peek(first) && first == ',') {
                get(first);
                continue;
            }
            // The expected array must exist in the root object.
            return false;
        }
    }

    bool readObject() {
        ws();
        uint8_t first;
        if (!peek(first) || first != '{') return false;
        size_t used = 0;
        char closing[32];
        uint8_t depth = 0;
        bool quoted = false, escaped = false;
        do {
            uint8_t c;
            if (used + 1 >= CATALOG_OBJECT_CAPACITY || !get(c)) return false;
            object_[used++] = static_cast<char>(c);
            if (quoted) {
                if (escaped) escaped = false;
                else if (c == '\\') escaped = true;
                else if (c == '"') quoted = false;
            } else {
                if (c == '"') quoted = true;
                else if (c == '{' || c == '[') {
                    if (depth >= sizeof(closing)) return false;
                    closing[depth++] = c == '{' ? '}' : ']';
                } else if (c == '}' || c == ']') {
                    if (depth == 0 || closing[depth - 1] != static_cast<char>(c))
                        return false;
                    --depth;
                }
            }
        } while (depth != 0);
        object_[used] = '\0';
        return true;
    }

    bool nextObjectOrEnd() {
        ws();
        uint8_t c;
        if (!peek(c)) return false;
        if (c == ',') { get(c); return true; }
        if (c == ']') { get(c); arrayClosed_ = true; return false; }
        return false;
    }

    bool finish() {
        ws();
        uint8_t extra;
        if (wrappedRoot_) {
            if (!peek(extra)) return false;
            if (extra == ',') {
                get(extra);
                while (true) {
                    ws();
                    char key[32];
                    if (!readStringToken(key, sizeof(key)) || !take(':') ||
                        !skipValue()) return false;
                    ws();
                    if (!peek(extra)) return false;
                    if (extra == '}') break;
                    if (extra != ',') return false;
                    get(extra);
                }
            } else if (extra != '}') {
                return false;
            }
            if (!get(extra) || extra != '}') return false;
        }
        ws();
        return arrayClosed_ && !ioError_ && consumed_ == length_ && !peek(extra);
    }

    bool locate(const char* key, size_t& value) {
        const size_t keyLen = strlen(key);
        uint8_t depth = 0;
        for (size_t i = 0; object_[i]; ++i) {
            const char c = object_[i];
            if (c == '"' && depth == 1) {
                const size_t keyStart = i + 1;
                size_t finish = keyStart;
                bool escaped = false;
                while (object_[finish]) {
                    if (escaped) escaped = false;
                    else if (object_[finish] == '\\') escaped = true;
                    else if (object_[finish] == '"') break;
                    ++finish;
                }
                if (!object_[finish]) return false;
                size_t p = finish + 1;
                while (object_[p] == ' ' || object_[p] == '\t' ||
                       object_[p] == '\r' || object_[p] == '\n') ++p;
                if (object_[p] == ':' && finish - keyStart == keyLen &&
                    memcmp(object_ + keyStart, key, keyLen) == 0) {
                    ++p;
                    while (object_[p] == ' ' || object_[p] == '\t' ||
                           object_[p] == '\r' || object_[p] == '\n') ++p;
                    value = p;
                    return true;
                }
                i = finish;
                continue;
            }
            if (c == '"') {
                ++i;
                bool escaped = false;
                while (object_[i]) {
                    if (escaped) escaped = false;
                    else if (object_[i] == '\\') escaped = true;
                    else if (object_[i] == '"') break;
                    ++i;
                }
                if (!object_[i]) return false;
                continue;
            }
            if (c == '{' || c == '[') ++depth;
            else if (c == '}' || c == ']') { if (depth) --depth; }
        }
        return false;
    }

    bool stringField(const char* key, char* out, size_t capacity, bool required = false,
                     bool truncate = false) {
        size_t p;
        out[0] = '\0';
        if (!locate(key, p)) return !required;
        if (object_[p] != '"') return false;
        ++p;
        size_t n = 0;
        while (object_[p] && object_[p] != '"') {
            char c = object_[p++];
            if (c == '\\') {
                c = object_[p++];
                if (!c) return false;
                if (c == 'n') c = '\n';
                else if (c == 'r') c = '\r';
                else if (c == 't') c = '\t';
                else if (c != '"' && c != '\\' && c != '/') return false;
            }
            if (n + 1 < capacity) out[n++] = c;
            else if (!truncate) return false;
        }
        if (object_[p] != '"') return false;
        // Keep truncation on a UTF-8 character boundary.
        if (truncate && n > 0) {
            size_t lead = n;
            while (lead > 0 &&
                   (static_cast<uint8_t>(out[lead - 1]) & 0xC0) == 0x80) --lead;
            if (lead > 0) {
                const uint8_t first = static_cast<uint8_t>(out[lead - 1]);
                const size_t expected = (first & 0xE0) == 0xC0 ? 2 :
                    ((first & 0xF0) == 0xE0 ? 3 :
                     ((first & 0xF8) == 0xF0 ? 4 : 1));
                if (expected > n - (lead - 1)) n = lead - 1;
            }
        }
        out[n] = '\0';
        return true;
    }

    bool valueField(const char* key, char* out, size_t capacity) {
        size_t p;
        out[0] = '\0';
        if (!locate(key, p)) return true;
        if (object_[p] == '"') return stringField(key, out, capacity);
        size_t n = 0;
        while (object_[p] && object_[p] != ',' && object_[p] != '}' &&
               object_[p] != ' ' && object_[p] != '\r' &&
               object_[p] != '\n' && object_[p] != '\t') {
            if (n + 1 >= capacity) return false;
            out[n++] = object_[p++];
        }
        out[n] = '\0';
        if (strcmp(out, "null") == 0) out[0] = '\0';
        return true;
    }

    bool integerField(const char* key, int32_t& out) {
        size_t p;
        out = 0;
        if (!locate(key, p) || object_[p] < '0' || object_[p] > '9')
            return false;
        uint16_t value = 0;
        uint8_t digits = 0;
        while (object_[p] >= '0' && object_[p] <= '9') {
            if (++digits > 3) return false;
            value = static_cast<uint16_t>(value * 10 + object_[p++] - '0');
        }
        while (object_[p] == ' ' || object_[p] == '\t' ||
               object_[p] == '\r' || object_[p] == '\n') ++p;
        if (value == 0 || value > 999 ||
            (object_[p] != ',' && object_[p] != '}')) return false;
        out = static_cast<int32_t>(value);
        return true;
    }
};

inline bool parseProductCatalog(CatalogReadByte reader, void* readerContext,
                                size_t length, ProductRecordHandler handler,
                                void* context, uint8_t& count) {
    CatalogJsonReader parser(reader, readerContext, length);
    return parser.products(handler, context, count);
}

inline bool parseTemplateCatalog(CatalogReadByte reader, void* readerContext,
                                 size_t length, TemplateRecordHandler handler,
                                 void* context, uint8_t& count) {
    CatalogJsonReader parser(reader, readerContext, length);
    return parser.templates(handler, context, count);
}

} // namespace scaleprinter
