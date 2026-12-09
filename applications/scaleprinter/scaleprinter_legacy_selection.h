#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Compatibility persistence for the identifiers used by ScalePrinter v0.8.
// Files retain their historical names and plain-text format.
namespace scaleprinter {

static const char PRODUCT_SELECTION_PATH[] = "/selected_product.txt";
static const char TEMPLATE_SELECTION_PATH[] = "/selected_template.txt";
static const size_t SELECTION_ID_CAPACITY = 64;

inline bool loadLegacySelection(const char* path, char* destination,
                                size_t capacity)
{
    if (destination == nullptr || capacity < 2) return false;
    destination[0] = '\0';
    size_t fileSize = 0;
    if (!commonAppFileOpenRead(path, fileSize)) return false;
    if (fileSize == 0 || fileSize >= capacity) {
        commonAppFileClose();
        return false;
    }

    const int read = commonAppFileRead(
        reinterpret_cast<uint8_t*>(destination), capacity - 1);
    commonAppFileClose();
    if (read <= 0 || static_cast<size_t>(read) != fileSize) {
        destination[0] = '\0';
        return false;
    }

    size_t length = static_cast<size_t>(read);
    while (length > 0 &&
           (destination[length - 1] == '\r' || destination[length - 1] == '\n' ||
            destination[length - 1] == ' ' || destination[length - 1] == '\t'))
        --length;
    size_t first = 0;
    while (first < length &&
           (destination[first] == ' ' || destination[first] == '\t'))
        ++first;
    if (first > 0) {
        memmove(destination, destination + first, length - first);
        length -= first;
    }
    destination[length] = '\0';
    return length > 0;
}

inline bool saveLegacySelection(const char* path, const char* identifier)
{
    if (identifier == nullptr) return false;
    const size_t length = strlen(identifier);
    if (length == 0 || length >= SELECTION_ID_CAPACITY) return false;

    static const char temporaryPath[] = "/selection.tmp";
    if (!commonAppFileOpenWrite(temporaryPath)) return false;
    const size_t written = commonAppFileWrite(
        reinterpret_cast<const uint8_t*>(identifier), length);
    commonAppFileClose();
    if (written != length) {
        commonAppFileRemove(temporaryPath);
        return false;
    }
    return commonAppFileCommitReplace(temporaryPath, path);
}

inline bool loadSelectedProductId(char* destination, size_t capacity)
{
    return loadLegacySelection(PRODUCT_SELECTION_PATH, destination, capacity);
}

inline bool saveSelectedProductId(const char* identifier)
{
    return saveLegacySelection(PRODUCT_SELECTION_PATH, identifier);
}

inline bool loadSelectedTemplateId(char* destination, size_t capacity)
{
    return loadLegacySelection(TEMPLATE_SELECTION_PATH, destination, capacity);
}

inline bool saveSelectedTemplateId(const char* identifier)
{
    return saveLegacySelection(TEMPLATE_SELECTION_PATH, identifier);
}

} // namespace scaleprinter
