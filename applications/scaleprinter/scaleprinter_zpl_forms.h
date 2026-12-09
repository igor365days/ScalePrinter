#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace scaleprinter {

struct ZplFormRange
{
    size_t offset;
    size_t length;
};

inline bool findZplBytes(const uint8_t* data, size_t length,
                         const char* needle, size_t needleLength,
                         size_t from, size_t& found)
{
    if (data == nullptr || needle == nullptr || needleLength == 0 ||
        from > length || needleLength > length - from)
        return false;

    const size_t last = length - needleLength;
    for (size_t i = from; i <= last; ++i) {
        if (memcmp(data + i, needle, needleLength) == 0) {
            found = i;
            return true;
        }
    }
    return false;
}

// Locate the complete ^XA ... ^DFE:<name> ... ^XZ block without copying it.
// Returned offsets refer to the original template buffer.
inline bool locateStoredZplForm(const uint8_t* data, size_t length,
                                const char* formName, ZplFormRange& range)
{
    range.offset = 0;
    range.length = 0;
    if (data == nullptr || formName == nullptr || formName[0] == '\0' ||
        length < 6)
        return false;

    const size_t nameLength = strlen(formName);
    size_t marker = 0;
    if (!findZplBytes(data, length, "^DFE:", 5, 0, marker))
        return false;
    if (!findZplBytes(data, length, formName, nameLength, marker + 5, marker))
        return false;

    size_t blockStart = 0;
    size_t search = 0;
    size_t candidate = 0;
    bool startFound = false;
    while (findZplBytes(data, length, "^XA", 3, search, candidate)) {
        if (candidate > marker) break;
        blockStart = candidate;
        startFound = true;
        search = candidate + 3;
    }
    if (!startFound) return false;

    size_t blockEnd = 0;
    if (!findZplBytes(data, length, "^XZ", 3, marker + 5 + nameLength, blockEnd))
        return false;

    range.offset = blockStart;
    range.length = blockEnd + 3 - blockStart;
    return range.length != 0;
}

// Stateful byte scanner shared by the LittleFS transport and native tests.
// Feed bytes in any chunk size; offsets remain absolute file offsets.
struct ZplFormStreamScanner
{
    char marker[80];
    size_t markerLength;
    size_t absolute;
    size_t lastXa;
    size_t blockStart;
    size_t markerEnd;
    size_t endOffset;
    int xaMatch;
    int markerMatch;
    int xzMatch;
    bool xaFound;
    bool markerFound;
    bool complete;
    bool valid;

    bool begin(const char* formName)
    {
        *this = ZplFormStreamScanner();
        if (formName == nullptr || formName[0] == '\0') return false;
        const size_t nameLength = strlen(formName);
        markerLength = 5 + nameLength;
        if (markerLength >= sizeof(marker)) return false;
        memcpy(marker, "^DFE:", 5);
        memcpy(marker + 5, formName, nameLength + 1);
        valid = true;
        return true;
    }

    void feed(const uint8_t* bytes, size_t length)
    {
        if (!valid || complete || bytes == nullptr) return;
        for (size_t i = 0; i < length; ++i, ++absolute) {
            const char c = static_cast<char>(bytes[i]);
            xaMatch = c == "^XA"[xaMatch] ? xaMatch + 1 : (c == '^' ? 1 : 0);
            if (xaMatch == 3) {
                lastXa = absolute - 2;
                xaFound = true;
                xaMatch = 0;
            }

            if (!markerFound) {
                markerMatch = c == marker[markerMatch]
                    ? markerMatch + 1 : (c == marker[0] ? 1 : 0);
                if (markerMatch == static_cast<int>(markerLength)) {
                    if (!xaFound || lastXa > absolute) {
                        valid = false;
                        return;
                    }
                    blockStart = lastXa;
                    markerEnd = absolute + 1;
                    markerFound = true;
                    markerMatch = 0;
                }
            } else if (absolute >= markerEnd) {
                xzMatch = c == "^XZ"[xzMatch] ? xzMatch + 1 : (c == '^' ? 1 : 0);
                if (xzMatch == 3) {
                    endOffset = absolute + 1;
                    complete = true;
                    return;
                }
            }
        }
    }

    bool result(ZplFormRange& range) const
    {
        range.offset = range.length = 0;
        if (!valid || !complete || endOffset <= blockStart) return false;
        range.offset = blockStart;
        range.length = endOffset - blockStart;
        return true;
    }
};

} // namespace scaleprinter
