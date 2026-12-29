#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "scaleprinter_catalog_json.h"
#include "scaleprinter_legacy_selection.h"

// APPLICATION-side catalog access. Files are read only in the APPLICATION
// worker; a 64-byte refill buffer bounds temporary RAM independently of file size.
namespace scaleprinter {

static const char PRODUCT_CATALOG_PATH[] = "/products.json";
static const char TEMPLATE_CATALOG_PATH[] = "/templates.json";
static const size_t CATALOG_READ_CHUNK = 64;

struct CatalogFileReader {
    uint8_t buffer[CATALOG_READ_CHUNK];
    size_t position;
    size_t available;
    size_t fileLength;
    bool failed;
};

static ProductRecord selectedProductRecord = {};
static TemplateRecord selectedTemplateRecord = {};
static char selectedProductIdentifier[SELECTION_ID_CAPACITY] = {};
static char selectedTemplateIdentifier[SELECTION_ID_CAPACITY] = {};
static bool selectedProductAvailable = false;
static bool selectedTemplateAvailable = false;
static bool productCatalogReadable = false;
static bool templateCatalogReadable = false;
static uint8_t productCatalogCount = 0;
static uint8_t templateCatalogCount = 0;

inline bool readCatalogByte(void* context, uint8_t& value)
{
    CatalogFileReader* reader = static_cast<CatalogFileReader*>(context);
    if (reader == nullptr || reader->failed) return false;
    if (reader->position >= reader->available) {
        const int count = commonAppFileRead(reader->buffer, sizeof(reader->buffer));
        if (count <= 0) {
            reader->failed = true;
            return false;
        }
        reader->position = 0;
        reader->available = static_cast<size_t>(count);
    }
    value = reader->buffer[reader->position++];
    return true;
}

struct SelectedProductCapture {
    const char* identifier;
    bool found;
};

inline bool captureSelectedProduct(const ProductRecord& record, void* context)
{
    SelectedProductCapture* capture =
        static_cast<SelectedProductCapture*>(context);
    if (capture == nullptr || capture->identifier == nullptr) return true;
    if (strcmp(record.id, capture->identifier) == 0) {
        selectedProductRecord = record;
        capture->found = true;
    }
    return true;
}

struct SelectedTemplateCapture {
    const char* identifier;
    bool found;
};

inline bool captureSelectedTemplate(const TemplateRecord& record, void* context)
{
    SelectedTemplateCapture* capture =
        static_cast<SelectedTemplateCapture*>(context);
    if (capture == nullptr || capture->identifier == nullptr) return true;
    if (strcmp(record.id, capture->identifier) == 0) {
        selectedTemplateRecord = record;
        capture->found = true;
    }
    return true;
}

inline bool recoverProductCatalogBackup()
{
    static const char backupPath[] = "/products.bak";
    const bool catalogExists = commonAppFileExists(PRODUCT_CATALOG_PATH);
    const bool backupExists = commonAppFileExists(backupPath);
    if (!backupExists) return true;
    if (!catalogExists) return commonAppFileRename(backupPath, PRODUCT_CATALOG_PATH);
    return commonAppFileRemove(backupPath);
}

inline bool loadSelectedProductCatalog()
{
    if (!recoverProductCatalogBackup()) return false;
    selectedProductAvailable = false;
    productCatalogReadable = false;
    productCatalogCount = 0;
    selectedProductIdentifier[0] = '\0';
    // Selection is optional; still validate/count the catalog on first boot.
    (void)loadSelectedProductId(selectedProductIdentifier,
                                sizeof(selectedProductIdentifier));

    size_t fileLength = 0;
    if (!commonAppFileOpenRead(PRODUCT_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    SelectedProductCapture capture = {selectedProductIdentifier, false};
    const bool parsed = parseProductCatalog(
        readCatalogByte, &reader, fileLength, captureSelectedProduct,
        &capture, productCatalogCount);
    commonAppFileClose();
    productCatalogReadable = parsed && !reader.failed;
    selectedProductAvailable = productCatalogReadable && capture.found;
    return productCatalogReadable;
}

inline bool loadSelectedTemplateCatalog()
{
    selectedTemplateAvailable = false;
    templateCatalogReadable = false;
    templateCatalogCount = 0;
    selectedTemplateIdentifier[0] = '\0';
    // Selection is optional; still validate/count the catalog on first boot.
    (void)loadSelectedTemplateId(selectedTemplateIdentifier,
                                 sizeof(selectedTemplateIdentifier));

    size_t fileLength = 0;
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    SelectedTemplateCapture capture = {selectedTemplateIdentifier, false};
    const bool parsed = parseTemplateCatalog(
        readCatalogByte, &reader, fileLength, captureSelectedTemplate,
        &capture, templateCatalogCount);
    commonAppFileClose();
    templateCatalogReadable = parsed && !reader.failed;
    selectedTemplateAvailable = templateCatalogReadable && capture.found;
    return templateCatalogReadable;
}

struct ProductLookup {
    const char* identifier;
    bool found;
};

inline bool captureProductById(const ProductRecord& record, void* context)
{
    ProductLookup* lookup = static_cast<ProductLookup*>(context);
    if (lookup != nullptr && lookup->identifier != nullptr &&
        strcmp(record.id, lookup->identifier) == 0) {
        selectedProductRecord = record;
        lookup->found = true;
    }
    return true;
}

inline bool acceptAnyTemplateRecord(const TemplateRecord&, void*) { return true; }

struct TemplateLookup {
    const char* identifier;
    bool found;
};

inline bool captureTemplateById(const TemplateRecord& record, void* context)
{
    TemplateLookup* lookup = static_cast<TemplateLookup*>(context);
    if (lookup != nullptr && lookup->identifier != nullptr &&
        strcmp(record.id, lookup->identifier) == 0) {
        selectedTemplateRecord = record;
        lookup->found = true;
    }
    return true;
}


struct ProductIndexLookup {
    uint8_t target;
    uint8_t current;
    ProductRecord* destination;
    bool found;
};

inline bool captureProductAtIndex(const ProductRecord& record, void* context)
{
    ProductIndexLookup* lookup = static_cast<ProductIndexLookup*>(context);
    if (lookup == nullptr || lookup->destination == nullptr) return false;
    if (lookup->current == lookup->target) {
        *lookup->destination = record;
        lookup->found = true;
        return false; // Stop parsing as soon as the requested record is captured.
    }
    ++lookup->current;
    return true;
}

inline bool loadProductAtIndex(uint8_t index, ProductRecord& destination)
{
    if (index >= CATALOG_MAX_PRODUCTS) return false;
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(PRODUCT_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    ProductIndexLookup lookup = {index, 0, &destination, false};
    uint8_t count = 0;
    const bool parsed = parseProductCatalog(
        readCatalogByte, &reader, fileLength, captureProductAtIndex,
        &lookup, count);
    commonAppFileClose();
    // The record callback intentionally stops the parser at the target index.
    // Catalog integrity is validated on upload and during selection loading.
    return (parsed || lookup.found) && !reader.failed && lookup.found;
}

struct TemplateIndexLookup {
    uint8_t target;
    uint8_t current;
    TemplateRecord* destination;
    bool found;
};

inline bool captureTemplateAtIndex(const TemplateRecord& record, void* context)
{
    TemplateIndexLookup* lookup = static_cast<TemplateIndexLookup*>(context);
    if (lookup == nullptr || lookup->destination == nullptr) return false;
    if (lookup->current == lookup->target) {
        *lookup->destination = record;
        lookup->found = true;
        return false; // Stop parsing as soon as the requested record is captured.
    }
    ++lookup->current;
    return true;
}

inline bool loadTemplateAtIndex(uint8_t index, TemplateRecord& destination)
{
    if (index >= CATALOG_MAX_TEMPLATES) return false;
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    TemplateIndexLookup lookup = {index, 0, &destination, false};
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(
        readCatalogByte, &reader, fileLength, captureTemplateAtIndex,
        &lookup, count);
    commonAppFileClose();
    // The record callback intentionally stops the parser at the target index.
    // Catalog integrity is validated on upload and during selection loading.
    return (parsed || lookup.found) && !reader.failed && lookup.found;
}

struct TemplateChunkLookup {
    uint8_t target;
    uint8_t current;
    size_t offset;
    uint8_t* output;
    size_t capacity;
    size_t totalSize;
    size_t bytesRead;
    bool found;
};

inline bool captureTemplateChunk(const TemplateRecord& record, void* context)
{
    TemplateChunkLookup* lookup = static_cast<TemplateChunkLookup*>(context);
    if (lookup == nullptr || lookup->output == nullptr) return false;
    if (lookup->current != lookup->target) {
        ++lookup->current;
        return true;
    }
    lookup->totalSize = sizeof(record);
    if (lookup->offset > lookup->totalSize) return false;
    size_t count = lookup->totalSize - lookup->offset;
    if (count > lookup->capacity) count = lookup->capacity;
    if (count != 0) {
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&record);
        memcpy(lookup->output, bytes + lookup->offset, count);
    }
    lookup->bytesRead = count;
    lookup->found = true;
    return false;
}

inline bool readTemplateAtIndexChunk(uint8_t index, size_t offset,
                                     uint8_t* output, size_t capacity,
                                     size_t& totalSize, size_t& bytesRead)
{
    totalSize = 0;
    bytesRead = 0;
    if (index >= CATALOG_MAX_TEMPLATES || output == nullptr || capacity == 0)
        return false;
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    TemplateChunkLookup lookup = {index, 0, offset, output, capacity, 0, 0, false};
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(
        readCatalogByte, &reader, fileLength, captureTemplateChunk,
        &lookup, count);
    commonAppFileClose();
    if ((!parsed && !lookup.found) || reader.failed || !lookup.found)
        return false;
    totalSize = lookup.totalSize;
    bytesRead = lookup.bytesRead;
    return true;
}

inline bool catalogIdentifierValid(const char* identifier)
{
    if (identifier == nullptr) return false;
    const size_t length = strlen(identifier);
    if (length == 0 || length >= SELECTION_ID_CAPACITY) return false;
    for (size_t i = 0; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(identifier[i]);
        if (c < 0x20 || c == 0x7F) return false;
    }
    return true;
}

inline bool selectProductById(const char* identifier)
{
    if (!catalogIdentifierValid(identifier)) return false;
    selectedProductAvailable = false;
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(PRODUCT_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    ProductLookup lookup = {};
    lookup.identifier = identifier;
    uint8_t count = 0;
    const bool parsed = parseProductCatalog(
        readCatalogByte, &reader, fileLength, captureProductById,
        &lookup, count);
    commonAppFileClose();
    if (!parsed || reader.failed || !lookup.found) return false;
    if (!saveSelectedProductId(identifier)) return false;
    memcpy(selectedProductIdentifier, identifier, strlen(identifier) + 1);
    selectedProductAvailable = true;
    productCatalogReadable = true;
    productCatalogCount = count;
    return true;
}

inline bool selectTemplateById(const char* identifier)
{
    if (!catalogIdentifierValid(identifier)) return false;
    selectedTemplateAvailable = false;
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    TemplateLookup lookup = {};
    lookup.identifier = identifier;
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(
        readCatalogByte, &reader, fileLength, captureTemplateById,
        &lookup, count);
    commonAppFileClose();
    if (!parsed || reader.failed || !lookup.found) return false;
    if (!saveSelectedTemplateId(identifier)) return false;
    memcpy(selectedTemplateIdentifier, identifier, strlen(identifier) + 1);
    selectedTemplateAvailable = true;
    templateCatalogReadable = true;
    templateCatalogCount = count;
    return true;
}



struct TemplateAssetReference {
    const char* filename;
    bool referenced;
};

inline bool captureTemplateAssetReference(const TemplateRecord& record, void* context)
{
    TemplateAssetReference* reference = static_cast<TemplateAssetReference*>(context);
    if (reference == nullptr || reference->filename == nullptr) return false;
    if (strcmp(record.file, reference->filename) == 0 ||
        strcmp(record.preview, reference->filename) == 0 ||
        strcmp(record.manifest, reference->filename) == 0)
        reference->referenced = true;
    return true;
}

inline bool templateAssetReferenced(const char* filename)
{
    size_t fileLength = 0;
    // Fail closed: an unavailable or unreadable catalog cannot prove that
    // the asset is unused, so retain it.
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) return true;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    TemplateAssetReference reference = {filename, false};
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(
        readCatalogByte, &reader, fileLength, captureTemplateAssetReference,
        &reference, count);
    commonAppFileClose();
    return !parsed || reader.failed || reference.referenced;
}

inline bool recoverTemplateCatalogBackup()
{
    static const char backupPath[] = "/templates.bak";
    const bool catalogExists = commonAppFileExists(TEMPLATE_CATALOG_PATH);
    const bool backupExists = commonAppFileExists(backupPath);
    if (!backupExists) return true;
    if (!catalogExists) return commonAppFileRename(backupPath, TEMPLATE_CATALOG_PATH);
    return commonAppFileRemove(backupPath);
}

struct CatalogFileCursor {
    size_t offset;
    size_t fileLength;
    size_t position;
    size_t available;
    uint8_t buffer[CATALOG_READ_CHUNK];
    bool failed;
};

inline bool catalogCursorPeek(CatalogFileCursor& cursor, uint8_t& value)
{
    if (cursor.failed || cursor.offset >= cursor.fileLength) return false;
    if (cursor.position >= cursor.available) {
        size_t actualSize = 0;
        size_t bytesRead = 0;
        if (!commonAppFileReadAt(TEMPLATE_CATALOG_PATH, cursor.offset,
                                 cursor.buffer, sizeof(cursor.buffer),
                                 actualSize, bytesRead) ||
            actualSize != cursor.fileLength || bytesRead == 0) {
            cursor.failed = true;
            return false;
        }
        cursor.position = 0;
        cursor.available = bytesRead;
    }
    value = cursor.buffer[cursor.position];
    return true;
}

inline bool catalogCursorGet(CatalogFileCursor& cursor, uint8_t& value)
{
    if (!catalogCursorPeek(cursor, value)) return false;
    ++cursor.position;
    ++cursor.offset;
    return true;
}

inline void catalogCursorSkipWhitespace(CatalogFileCursor& cursor)
{
    uint8_t value = 0;
    while (catalogCursorPeek(cursor, value) &&
           (value == ' ' || value == '\r' || value == '\n' || value == '\t'))
        catalogCursorGet(cursor, value);
}

inline bool catalogCursorString(CatalogFileCursor& cursor, char* output,
                                size_t capacity)
{
    uint8_t value = 0;
    if (capacity == 0 || !catalogCursorGet(cursor, value) || value != '"')
        return false;
    size_t used = 0;
    while (catalogCursorGet(cursor, value)) {
        if (value == '"') {
            output[used] = '\0';
            return true;
        }
        if (value == '\\') {
            if (!catalogCursorGet(cursor, value)) return false;
            if (value == 'n') value = '\n';
            else if (value == 'r') value = '\r';
            else if (value == 't') value = '\t';
            else if (value != '"' && value != '\\' && value != '/') return false;
        }
        if (value < 0x20 || used + 1 >= capacity) return false;
        output[used++] = static_cast<char>(value);
    }
    return false;
}

inline bool catalogCursorSkipValue(CatalogFileCursor& cursor)
{
    catalogCursorSkipWhitespace(cursor);
    uint8_t value = 0;
    if (!catalogCursorPeek(cursor, value)) return false;
    if (value == '"') {
        // Skip strings without retaining their contents.
        if (!catalogCursorGet(cursor, value)) return false;
        bool escaped = false;
        while (catalogCursorGet(cursor, value)) {
            if (escaped) escaped = false;
            else if (value == '\\') escaped = true;
            else if (value == '"') return true;
        }
        return false;
    }
    if (value == '{' || value == '[') {
        char closings[32];
        uint8_t depth = 0;
        bool quoted = false, escaped = false;
        do {
            if (!catalogCursorGet(cursor, value)) return false;
            if (quoted) {
                if (escaped) escaped = false;
                else if (value == '\\') escaped = true;
                else if (value == '"') quoted = false;
            } else if (value == '"') quoted = true;
            else if (value == '{' || value == '[') {
                if (depth >= sizeof(closings)) return false;
                closings[depth++] = value == '{' ? '}' : ']';
            } else if (value == '}' || value == ']') {
                if (depth == 0 || closings[depth - 1] != static_cast<char>(value))
                    return false;
                --depth;
            }
        } while (depth != 0);
        return true;
    }
    while (catalogCursorPeek(cursor, value)) {
        if (value == ',' || value == '}' || value == ']') return true;
        catalogCursorGet(cursor, value);
    }
    return !cursor.failed;
}

inline bool findTemplateArrayStart(size_t fileLength, size_t& arrayStart)
{
    CatalogFileCursor cursor = {0, fileLength, 0, 0, {0}, false};
    catalogCursorSkipWhitespace(cursor);
    uint8_t value = 0;
    if (!catalogCursorGet(cursor, value)) return false;
    if (value == '[') {
        arrayStart = 0;
        // Account for leading whitespace.
        arrayStart = cursor.offset - 1;
        return true;
    }
    if (value != '{') return false;

    while (!cursor.failed) {
        catalogCursorSkipWhitespace(cursor);
        if (!catalogCursorGet(cursor, value)) return false;
        if (value == '}') return false;
        if (value != '"') return false;
        // Rewind one byte so the shared string decoder consumes the opening quote.
        --cursor.offset;
        --cursor.position;
        char key[32];
        if (!catalogCursorString(cursor, key, sizeof(key))) return false;
        catalogCursorSkipWhitespace(cursor);
        if (!catalogCursorGet(cursor, value) || value != ':') return false;
        catalogCursorSkipWhitespace(cursor);
        if (strcmp(key, "templates") == 0) {
            if (!catalogCursorPeek(cursor, value) || value != '[') return false;
            arrayStart = cursor.offset;
            return true;
        }
        if (!catalogCursorSkipValue(cursor)) return false;
        catalogCursorSkipWhitespace(cursor);
        if (!catalogCursorGet(cursor, value)) return false;
        if (value == '}') return false;
        if (value != ',') return false;
    }
    return false;
}

inline void catalogMemorySkipWhitespace(const char*& p)
{
    while (*p == ' ' || *p == '\r' || *p == '\n' || *p == '\t') ++p;
}

inline bool catalogMemoryString(const char*& p, char* output, size_t capacity)
{
    if (capacity == 0 || *p++ != '"') return false;
    size_t used = 0;
    while (*p) {
        char value = *p++;
        if (value == '"') {
            output[used] = '\0';
            return true;
        }
        if (value == '\\') {
            value = *p++;
            if (!value) return false;
            if (value == 'n') value = '\n';
            else if (value == 'r') value = '\r';
            else if (value == 't') value = '\t';
            else if (value != '"' && value != '\\' && value != '/') return false;
        }
        if (static_cast<unsigned char>(value) < 0x20 || used + 1 >= capacity)
            return false;
        output[used++] = value;
    }
    return false;
}

inline bool catalogMemorySkipValue(const char*& p)
{
    catalogMemorySkipWhitespace(p);
    if (*p == '"') {
        ++p;
        bool escaped = false;
        while (*p) {
            const char value = *p++;
            if (escaped) escaped = false;
            else if (value == '\\') escaped = true;
            else if (value == '"') return true;
        }
        return false;
    }
    if (*p == '{' || *p == '[') {
        char closings[32];
        uint8_t depth = 0;
        bool quoted = false, escaped = false;
        do {
            const char value = *p++;
            if (!value) return false;
            if (quoted) {
                if (escaped) escaped = false;
                else if (value == '\\') escaped = true;
                else if (value == '"') quoted = false;
            } else if (value == '"') quoted = true;
            else if (value == '{' || value == '[') {
                if (depth >= sizeof(closings)) return false;
                closings[depth++] = value == '{' ? '}' : ']';
            } else if (value == '}' || value == ']') {
                if (depth == 0 || closings[depth - 1] != value) return false;
                --depth;
            }
        } while (depth != 0);
        return true;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']') ++p;
    return true;
}


inline bool catalogObjectAssetFields(char* object, char* file, size_t fileCapacity,
                                     char* preview, size_t previewCapacity,
                                     char* manifest, size_t manifestCapacity)
{
    const char* p = object;
    catalogMemorySkipWhitespace(p);
    if (*p++ != '{') return false;
    bool haveFile = false;
    if(manifest&&manifestCapacity)manifest[0]='\\0';
    while (*p) {
        catalogMemorySkipWhitespace(p);
        if (*p == '}') break;
        char key[32];
        if (!catalogMemoryString(p, key, sizeof(key))) return false;
        catalogMemorySkipWhitespace(p);
        if (*p++ != ':') return false;
        catalogMemorySkipWhitespace(p);
        if (strcmp(key, "file") == 0) {
            if (!catalogMemoryString(p, file, fileCapacity)) return false;
            haveFile = true;
        } else if (strcmp(key, "preview") == 0) {
            if (!catalogMemoryString(p, preview, previewCapacity)) return false;
        } else if (strcmp(key, "manifest") == 0) {
            if (!catalogMemoryString(p, manifest, manifestCapacity)) return false;
        } else if (!catalogMemorySkipValue(p)) {
            return false;
        }
        catalogMemorySkipWhitespace(p);
        if (*p == ',') { ++p; continue; }
        if (*p == '}') break;
        return false;
    }
    return haveFile;
}

inline bool catalogObjectIdentifier(char* object, char* identifier,
                                    size_t capacity)
{
    const char* p = object;
    catalogMemorySkipWhitespace(p);
    if (*p++ != '{') return false;
    while (*p) {
        catalogMemorySkipWhitespace(p);
        if (*p == '}') return false;
        char key[32];
        if (!catalogMemoryString(p, key, sizeof(key))) return false;
        catalogMemorySkipWhitespace(p);
        if (*p++ != ':') return false;
        catalogMemorySkipWhitespace(p);
        if (strcmp(key, "id") == 0)
            return catalogMemoryString(p, identifier, capacity) &&
                   catalogIdentifierValid(identifier);
        if (!catalogMemorySkipValue(p)) return false;
        catalogMemorySkipWhitespace(p);
        if (*p == ',') { ++p; continue; }
        return false;
    }
    return false;
}

inline bool catalogWriteRange(const char* sourcePath, size_t start, size_t end)
{
    uint8_t buffer[CATALOG_READ_CHUNK];
    while (start < end) {
        const size_t request = end - start < sizeof(buffer)
            ? end - start : sizeof(buffer);
        size_t actualSize = 0, bytesRead = 0;
        if (!commonAppFileReadAt(sourcePath, start, buffer, request,
                                 actualSize, bytesRead) ||
            actualSize < end || bytesRead != request ||
            commonAppFileWrite(buffer, bytesRead) != bytesRead)
            return false;
        start += bytesRead;
    }
    return true;
}

inline bool findTemplateArrayEnd(size_t fileLength, size_t arrayStart,
                                   size_t& arrayEnd)
{
    CatalogFileCursor cursor = {
        arrayStart + 1, fileLength, 0, 0, {0}, false
    };
    while (!cursor.failed) {
        catalogCursorSkipWhitespace(cursor);
        uint8_t value = 0;
        if (!catalogCursorPeek(cursor, value)) return false;
        if (value == ']') {
            arrayEnd = cursor.offset;
            return true;
        }
        if (value == ',') {
            catalogCursorGet(cursor, value);
            catalogCursorSkipWhitespace(cursor);
        }
        if (!catalogCursorPeek(cursor, value) || value != '{' ||
            !catalogCursorSkipValue(cursor))
            return false;
        catalogCursorSkipWhitespace(cursor);
        if (!catalogCursorPeek(cursor, value)) return false;
        if (value == ']') {
            arrayEnd = cursor.offset;
            return true;
        }
        if (value != ',') return false;
        catalogCursorGet(cursor, value);
    }
    return false;
}

inline bool validateTemplateCatalogFile(const char* path)
{
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(path, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(
        readCatalogByte, &reader, fileLength, acceptAnyTemplateRecord,
        nullptr, count);
    commonAppFileClose();
    return parsed && !reader.failed;
}

inline bool deleteTemplateById(const char* identifier)
{
    if (!catalogIdentifierValid(identifier) || !recoverTemplateCatalogBackup())
        return false;

    // Validate the source first; both legacy arrays and wrapped catalogs are
    // supported, and all unknown root/record fields remain byte-for-byte intact.
    size_t sourceLength = 0;
    if (!commonAppFileSize(TEMPLATE_CATALOG_PATH, sourceLength) ||
        sourceLength == 0 ||
        !validateTemplateCatalogFile(TEMPLATE_CATALOG_PATH))
        return false;

    size_t arrayStart = 0;
    if (!findTemplateArrayStart(sourceLength, arrayStart)) return false;

    static const char temporaryPath[] = "/templates.tmp";
    static const char backupPath[] = "/templates.bak";
    if (!commonAppFileOpenWrite(temporaryPath)) return false;

    bool ok = catalogWriteRange(TEMPLATE_CATALOG_PATH, 0, arrayStart + 1);
    CatalogFileCursor cursor = {
        arrayStart + 1, sourceLength, 0, 0, {0}, false
    };
    bool firstKept = true;
    bool found = false;
    bool duplicate = false;
    size_t arrayEnd = sourceLength;
    char removedFile[CATALOG_FILE_CAPACITY] = {};
    char removedPreview[CATALOG_FILE_CAPACITY] = {};
    char removedManifest[CATALOG_FILE_CAPACITY] = {};

    while (ok && !cursor.failed) {
        catalogCursorSkipWhitespace(cursor);
        uint8_t value = 0;
        if (!catalogCursorPeek(cursor, value)) { ok = false; break; }
        if (value == ']') {
            arrayEnd = cursor.offset;
            break;
        }
        if (value == ',') {
            catalogCursorGet(cursor, value);
            catalogCursorSkipWhitespace(cursor);
        }

        size_t objectLength = 0;
        uint8_t closings[32];
        uint8_t depth = 0;
        bool quoted = false, escaped = false;
        do {
            if (!catalogCursorGet(cursor, value) ||
                objectLength + 1 >= CATALOG_OBJECT_CAPACITY) {
                ok = false;
                break;
            }
            catalogObjectBuffer[objectLength++] = static_cast<char>(value);
            if (quoted) {
                if (escaped) escaped = false;
                else if (value == '\\') escaped = true;
                else if (value == '"') quoted = false;
            } else if (value == '"') quoted = true;
            else if (value == '{' || value == '[') {
                if (depth >= sizeof(closings)) { ok = false; break; }
                closings[depth++] = value == '{' ? '}' : ']';
            } else if (value == '}' || value == ']') {
                if (depth == 0 || closings[depth - 1] != value) {
                    ok = false;
                    break;
                }
                --depth;
            }
        } while (depth != 0);
        if (!ok) break;
        catalogObjectBuffer[objectLength] = '\0';

        char currentId[SELECTION_ID_CAPACITY] = {};
        if (!catalogObjectIdentifier(catalogObjectBuffer, currentId,
                                     sizeof(currentId))) {
            ok = false;
            break;
        }
        if (strcmp(currentId, identifier) == 0) {
            if (found) { duplicate = true; ok = false; break; }
            found = true;
            if (!catalogObjectAssetFields(catalogObjectBuffer,
                                          removedFile, sizeof(removedFile),
                                          removedPreview, sizeof(removedPreview),
                                          removedManifest, sizeof(removedManifest))) {
                ok = false;
                break;
            }
        } else {
            if (!firstKept && commonAppFileWrite(
                    reinterpret_cast<const uint8_t*>(","), 1) != 1) {
                ok = false;
                break;
            }
            if (commonAppFileWrite(
                    reinterpret_cast<const uint8_t*>(catalogObjectBuffer),
                    objectLength) != objectLength) {
                ok = false;
                break;
            }
            firstKept = false;
        }

        catalogCursorSkipWhitespace(cursor);
        if (!catalogCursorPeek(cursor, value)) { ok = false; break; }
        if (value == ',') {
            catalogCursorGet(cursor, value);
            continue;
        }
        if (value == ']') {
            arrayEnd = cursor.offset;
            break;
        }
        ok = false;
    }

    if (cursor.failed || !found || duplicate || arrayEnd >= sourceLength)
        ok = false;
    if (ok) ok = catalogWriteRange(TEMPLATE_CATALOG_PATH, arrayEnd, sourceLength);
    const bool closed = commonAppFileClose();
    if (!ok || !closed || !validateTemplateCatalogFile(temporaryPath)) {
        commonAppFileRemove(temporaryPath);
        return false;
    }

    // Keep the previous catalog recoverable until the replacement is active.
    if (!commonAppFileRename(TEMPLATE_CATALOG_PATH, backupPath)) {
        commonAppFileRemove(temporaryPath);
        return false;
    }
    if (!commonAppFileRename(temporaryPath, TEMPLATE_CATALOG_PATH)) {
        (void)commonAppFileRename(backupPath, TEMPLATE_CATALOG_PATH);
        commonAppFileRemove(temporaryPath);
        return false;
    }
    (void)commonAppFileRemove(backupPath);

    // Match the v0.8 behavior: deleting the selected template clears selection.
    char selectedId[SELECTION_ID_CAPACITY] = {};
    if (loadSelectedTemplateId(selectedId, sizeof(selectedId)) &&
        strcmp(selectedId, identifier) == 0) {
        (void)commonAppFileRemove(TEMPLATE_SELECTION_PATH);
    }

    // Remove assets only when the new catalog can prove they are unreferenced.
    char assetPath[80];
    if (removedFile[0] && !templateAssetReferenced(removedFile)) {
        const int length = snprintf(assetPath, sizeof(assetPath),
                                    "/templates/%s", removedFile);
        if (length > 0 && static_cast<size_t>(length) < sizeof(assetPath))
            (void)commonAppFileRemove(assetPath);
    }
    if (removedPreview[0] && strcmp(removedPreview, removedFile) != 0 &&
        !templateAssetReferenced(removedPreview)) {
        const int length = snprintf(assetPath, sizeof(assetPath),
                                    "/templates/%s", removedPreview);
        if (length > 0 && static_cast<size_t>(length) < sizeof(assetPath))
            (void)commonAppFileRemove(assetPath);
    }

    if (removedManifest[0] && strcmp(removedManifest, removedFile) != 0 &&
        strcmp(removedManifest, removedPreview) != 0 &&
        !templateAssetReferenced(removedManifest)) {
        const int length = snprintf(assetPath, sizeof(assetPath),
                                    "/templates/%s", removedManifest);
        if (length > 0 && static_cast<size_t>(length) < sizeof(assetPath))
            (void)commonAppFileRemove(assetPath);
    }

    (void)loadSelectedTemplateCatalog();
    return true;
}



inline bool catalogJsonAppend(char* output,size_t capacity,size_t& used,const char* text){
    if(output==nullptr||text==nullptr)return false;
    const size_t length=strlen(text);if(length>capacity-used-1)return false;
    memcpy(output+used,text,length);used+=length;output[used]='\\0';return true;
}

inline bool catalogJsonAppendString(char* output,size_t capacity,size_t& used,const char* value){
    if(!catalogJsonAppend(output,capacity,used,"\\\""))return false;
    for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value);*p;++p){
        char escaped[3]={0,0,0};
        if(*p=='\\\"'||*p=='\\\\'){escaped[0]='\\\\';escaped[1]=static_cast<char>(*p);}
        else if(*p=='\\n'){escaped[0]='\\\\';escaped[1]='n';}
        else if(*p=='\\r'){escaped[0]='\\\\';escaped[1]='r';}
        else if(*p=='\\t'){escaped[0]='\\\\';escaped[1]='t';}
        else if(*p<0x20)return false;
        else {escaped[0]=static_cast<char>(*p);}
        if(!catalogJsonAppend(output,capacity,used,escaped))return false;
    }
    return catalogJsonAppend(output,capacity,used,"\\\"");
}

inline bool catalogBuildTemplateRecordJson(const TemplateRecord& record,char* output,size_t capacity,size_t& length){
    length=0;if(output==nullptr||capacity==0)return false;output[0]='\\0';
    if(!catalogJsonAppend(output,capacity,length,"{\\\"id\\\":" )||
       !catalogJsonAppendString(output,capacity,length,record.id)||
       !catalogJsonAppend(output,capacity,length,",\\\"name\\\":" )||
       !catalogJsonAppendString(output,capacity,length,record.name)||
       !catalogJsonAppend(output,capacity,length,",\\\"description\\\":" )||
       !catalogJsonAppendString(output,capacity,length,record.description))return false;
    char number[48];
    int count=snprintf(number,sizeof(number),",\\\"width\\\":%ld,\\\"height\\\":%ld,\\\"file\\\":",
        static_cast<long>(record.width),static_cast<long>(record.height));
    if(count<=0||static_cast<size_t>(count)>=sizeof(number)||
       !catalogJsonAppend(output,capacity,length,number)||
       !catalogJsonAppendString(output,capacity,length,record.file)||
       !catalogJsonAppend(output,capacity,length,",\\\"preview\\\":" )||
       !catalogJsonAppendString(output,capacity,length,record.preview)||
       !catalogJsonAppend(output,capacity,length,",\\\"manifest\\\":" )||
       !catalogJsonAppendString(output,capacity,length,record.manifest)||
       !catalogJsonAppend(output,capacity,length,"}"))return false;
    return true;
}

inline bool upsertTemplateRecord(const TemplateRecord& record,TemplateRecord& previous,bool& existed){
    existed=false;memset(&previous,0,sizeof(previous));
    if(!catalogIdentifierValid(record.id)||!record.name[0]||
       !catalogAssetNameValid(record.file,false)||
       !catalogAssetNameValid(record.preview,true)||
       !catalogManifestNameValid(record.manifest)||
       record.width<=0||record.width>999||record.height<=0||record.height>999||
       !recoverTemplateCatalogBackup())return false;
    const bool hasCatalog=commonAppFileExists(TEMPLATE_CATALOG_PATH);
    size_t sourceLength=0;
    if(hasCatalog&&(!commonAppFileSize(TEMPLATE_CATALOG_PATH,sourceLength)||
       sourceLength==0||!validateTemplateCatalogFile(TEMPLATE_CATALOG_PATH)))return false;
    size_t arrayStart=0,arrayEnd=0;
    if(hasCatalog&&(!findTemplateArrayStart(sourceLength,arrayStart)||
       !findTemplateArrayEnd(sourceLength,arrayStart,arrayEnd)))return false;
    static const char temporaryPath[]="/templates.tmp";
    static const char backupPath[]="/templates.bak";
    static char newRecordJson[2048];
    size_t newRecordLength=0;
    if(!catalogBuildTemplateRecordJson(record,newRecordJson,sizeof(newRecordJson),newRecordLength)||
       !commonAppFileOpenWrite(temporaryPath))return false;
    bool ok=true,firstKept=true,found=false;
    uint8_t keptCount=0;
    if(hasCatalog)ok=catalogWriteRange(TEMPLATE_CATALOG_PATH,0,arrayStart+1);
    else ok=commonAppFileWrite(reinterpret_cast<const uint8_t*>("["),1)==1;
    CatalogFileCursor cursor={hasCatalog?arrayStart+1:0,sourceLength,0,0,{0},false};
    while(ok&&hasCatalog&&!cursor.failed){
        catalogCursorSkipWhitespace(cursor);uint8_t value=0;
        if(!catalogCursorPeek(cursor,value)){ok=false;break;}
        if(value==']'){arrayEnd=cursor.offset;break;}
        if(value==','){catalogCursorGet(cursor,value);catalogCursorSkipWhitespace(cursor);}
        size_t objectLength=0;uint8_t closings[32];uint8_t depth=0;bool quoted=false,escaped=false;
        do{
            if(!catalogCursorGet(cursor,value)||objectLength+1>=CATALOG_OBJECT_CAPACITY){ok=false;break;}
            catalogObjectBuffer[objectLength++]=static_cast<char>(value);
            if(quoted){if(escaped)escaped=false;else if(value=='\\\\')escaped=true;else if(value=='\\\"')quoted=false;}
            else if(value=='\\\"')quoted=true;
            else if(value=='{'||value=='['){if(depth>=sizeof(closings)){ok=false;break;}closings[depth++]=value=='{'?'}':']';}
            else if(value=='}'||value==']'){if(depth==0||closings[depth-1]!=value){ok=false;break;}--depth;}
        }while(depth!=0);
        if(!ok)break;catalogObjectBuffer[objectLength]='\\0';
        char currentId[SELECTION_ID_CAPACITY]={};
        if(!catalogObjectIdentifier(catalogObjectBuffer,currentId,sizeof(currentId))){ok=false;break;}
        if(strcmp(currentId,record.id)==0){
            if(found){ok=false;break;}found=true;existed=true;
            if(!catalogObjectAssetFields(catalogObjectBuffer,previous.file,sizeof(previous.file),
                previous.preview,sizeof(previous.preview),previous.manifest,sizeof(previous.manifest))){ok=false;break;}
        }else{
            if(!firstKept&&commonAppFileWrite(reinterpret_cast<const uint8_t*>(","),1)!=1){ok=false;break;}
            if(commonAppFileWrite(reinterpret_cast<const uint8_t*>(catalogObjectBuffer),objectLength)!=objectLength){ok=false;break;}
            firstKept=false;++keptCount;
        }
        catalogCursorSkipWhitespace(cursor);if(!catalogCursorPeek(cursor,value)){ok=false;break;}
        if(value==','){catalogCursorGet(cursor,value);continue;}
        if(value==']'){arrayEnd=cursor.offset;break;}ok=false;
    }
    if(hasCatalog&&(cursor.failed||arrayEnd>=sourceLength))ok=false;
    if(!existed&&keptCount>=CATALOG_MAX_TEMPLATES)ok=false;
    if(ok&&!firstKept&&commonAppFileWrite(reinterpret_cast<const uint8_t*>(","),1)!=1)ok=false;
    if(ok&&commonAppFileWrite(reinterpret_cast<const uint8_t*>(newRecordJson),newRecordLength)!=newRecordLength)ok=false;
    if(ok){
        if(hasCatalog)ok=catalogWriteRange(TEMPLATE_CATALOG_PATH,arrayEnd,sourceLength);
        else ok=commonAppFileWrite(reinterpret_cast<const uint8_t*>("]"),1)==1;
    }
    const bool closed=commonAppFileClose();
    if(!ok||!closed||!validateTemplateCatalogFile(temporaryPath)){commonAppFileRemove(temporaryPath);return false;}
    if(hasCatalog&&!commonAppFileRename(TEMPLATE_CATALOG_PATH,backupPath)){commonAppFileRemove(temporaryPath);return false;}
    if(!commonAppFileRename(temporaryPath,TEMPLATE_CATALOG_PATH)){
        if(hasCatalog)(void)commonAppFileRename(backupPath,TEMPLATE_CATALOG_PATH);
        commonAppFileRemove(temporaryPath);return false;
    }
    if(hasCatalog)(void)commonAppFileRemove(backupPath);
    (void)loadSelectedTemplateCatalog();
    return true;
}

inline bool clearTemplateStorage()
{
    if (!recoverTemplateCatalogBackup()) return false;
    static const char temporaryPath[] = "/templates.tmp";
    static const char backupPath[] = "/templates.bak";

    size_t sourceLength = 0;
    const bool catalogExists = commonAppFileExists(TEMPLATE_CATALOG_PATH);
    if (!catalogExists) {
        // Clearing a first-boot storage is valid too: create an empty catalog.
        if (!commonAppFileOpenWrite(temporaryPath)) return false;
        static const uint8_t emptyCatalog[] = {'[', ']'};
        const bool written = commonAppFileWrite(
            emptyCatalog, sizeof(emptyCatalog)) == sizeof(emptyCatalog);
        const bool closed = commonAppFileClose();
        if (!written || !closed ||
            !validateTemplateCatalogFile(temporaryPath) ||
            !commonAppFileCommitReplace(temporaryPath, TEMPLATE_CATALOG_PATH)) {
            commonAppFileRemove(temporaryPath);
            return false;
        }
    } else {
        if (!commonAppFileSize(TEMPLATE_CATALOG_PATH, sourceLength) ||
            sourceLength == 0 ||
            !validateTemplateCatalogFile(TEMPLATE_CATALOG_PATH))
            return false;

        size_t arrayStart = 0, arrayEnd = 0;
        if (!findTemplateArrayStart(sourceLength, arrayStart) ||
            !findTemplateArrayEnd(sourceLength, arrayStart, arrayEnd))
            return false;

        if (!commonAppFileOpenWrite(temporaryPath)) return false;
        bool ok = catalogWriteRange(TEMPLATE_CATALOG_PATH, 0, arrayStart + 1) &&
                  catalogWriteRange(TEMPLATE_CATALOG_PATH, arrayEnd, sourceLength);
        const bool closed = commonAppFileClose();
        if (!ok || !closed || !validateTemplateCatalogFile(temporaryPath)) {
            commonAppFileRemove(temporaryPath);
            return false;
        }

        if (!commonAppFileRename(TEMPLATE_CATALOG_PATH, backupPath)) {
            commonAppFileRemove(temporaryPath);
            return false;
        }
        if (!commonAppFileRename(temporaryPath, TEMPLATE_CATALOG_PATH)) {
            (void)commonAppFileRename(backupPath, TEMPLATE_CATALOG_PATH);
            commonAppFileRemove(temporaryPath);
            return false;
        }
        (void)commonAppFileRemove(backupPath);
    }

    (void)commonAppFileRemove(TEMPLATE_SELECTION_PATH);
    const bool assetsCleared = commonAppFileClearDirectory("/templates");
    (void)loadSelectedTemplateCatalog();
    return assetsCleared;
}

inline void loadCatalogSelections()
{
    // Missing catalogs/selections are a normal first-boot state. They must not
    // prevent scale UART operation; diagnostics expose availability separately.
    loadSelectedProductCatalog();
    loadSelectedTemplateCatalog();
}

inline const ProductRecord* getSelectedProductRecord()
{
    return selectedProductAvailable ? &selectedProductRecord : nullptr;
}

inline const TemplateRecord* getSelectedTemplateRecord()
{
    return selectedTemplateAvailable ? &selectedTemplateRecord : nullptr;
}

inline bool isProductCatalogReadable() { return productCatalogReadable; }
inline bool isTemplateCatalogReadable() { return templateCatalogReadable; }
inline uint8_t getProductCatalogCount() { return productCatalogCount; }
inline uint8_t getTemplateCatalogCount() { return templateCatalogCount; }

} // namespace scaleprinter
