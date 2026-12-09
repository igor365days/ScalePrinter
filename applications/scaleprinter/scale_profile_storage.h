#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <type_traits>
#include "scale_profile_model.h"

namespace scaleprinter {

static const uint8_t SCALE_PROFILE_STORAGE_VERSION = 1;
static const size_t SCALE_PROFILE_RECORD_BYTES = 68;
static const size_t SCALE_PROFILE_STORAGE_HEADER_BYTES = 12;
static const size_t SCALE_PROFILE_STORAGE_CRC_BYTES = 4;
static const size_t SCALE_PROFILE_STORAGE_MAX =
    SCALE_PROFILE_STORAGE_HEADER_BYTES +
    SCALE_PROFILE_CAPACITY * SCALE_PROFILE_RECORD_BYTES +
    SCALE_PROFILE_STORAGE_CRC_BYTES;

inline void profileWriteU16(uint8_t*& out, uint16_t value)
{
    *out++ = static_cast<uint8_t>(value);
    *out++ = static_cast<uint8_t>(value >> 8);
}

inline void profileWriteU32(uint8_t*& out, uint32_t value)
{
    *out++ = static_cast<uint8_t>(value);
    *out++ = static_cast<uint8_t>(value >> 8);
    *out++ = static_cast<uint8_t>(value >> 16);
    *out++ = static_cast<uint8_t>(value >> 24);
}

inline uint16_t profileReadU16(const uint8_t*& in)
{
    const uint16_t value = static_cast<uint16_t>(in[0]) |
        static_cast<uint16_t>(static_cast<uint16_t>(in[1]) << 8);
    in += 2;
    return value;
}

inline uint32_t profileReadU32(const uint8_t*& in)
{
    const uint32_t value = static_cast<uint32_t>(in[0]) |
        (static_cast<uint32_t>(in[1]) << 8) |
        (static_cast<uint32_t>(in[2]) << 16) |
        (static_cast<uint32_t>(in[3]) << 24);
    in += 4;
    return value;
}

inline uint32_t scaleProfileCrc32(const uint8_t* data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFUL;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320UL & (0UL - (crc & 1UL)));
    }
    return ~crc;
}

inline bool profileReadBool(uint8_t value, bool& result)
{
    if (value > 1) return false;
    result = value != 0;
    return true;
}

template <typename T>
inline bool profileReadField(const uint8_t*& in, ProfileValue<T>& field)
{
    const uint8_t rawValue = *in++;
    if (std::is_same<T, bool>::value && rawValue > 1) return false;
    field.value = static_cast<T>(rawValue);
    bool defined = false;
    if (!profileReadBool(*in++, defined)) return false;
    field.defined = defined;
    const uint8_t source = *in++;
    if (source > static_cast<uint8_t>(ProfileValueSource::MANUFACTURER_DEFAULT))
        return false;
    field.source = static_cast<ProfileValueSource>(source);
    return profileValueValid(field);
}

inline bool serializeScaleProfileSet(const ScaleProfileSet& set,
                                     uint32_t generation,
                                     uint8_t* destination,
                                     size_t capacity,
                                     size_t& written)
{
    written = 0;
    if (destination == nullptr || capacity < SCALE_PROFILE_STORAGE_MAX ||
        generation == 0 || !scaleProfileSetValid(set)) return false;

    uint8_t* out = destination;
    *out++ = 'S'; *out++ = 'P'; *out++ = 'R'; *out++ = 'F';
    *out++ = SCALE_PROFILE_STORAGE_VERSION;
    *out++ = set.count;
    profileWriteU16(out, set.selectedId);
    profileWriteU32(out, generation);

    for (uint8_t i = 0; i < set.count; ++i) {
        const ScaleProfile& p = set.profiles[i];
        profileWriteU16(out, p.id);
        memcpy(out, p.manufacturer, sizeof(p.manufacturer)); out += sizeof(p.manufacturer);
        memcpy(out, p.model, sizeof(p.model)); out += sizeof(p.model);
        *out++ = static_cast<uint8_t>(p.parser);
        *out++ = p.parserDefined ? 1 : 0;
        profileWriteU32(out, p.baud.value);
        *out++ = p.baud.defined ? 1 : 0; *out++ = static_cast<uint8_t>(p.baud.source);
        *out++ = p.dataBits.value; *out++ = p.dataBits.defined ? 1 : 0; *out++ = static_cast<uint8_t>(p.dataBits.source);
        *out++ = static_cast<uint8_t>(p.parity.value); *out++ = p.parity.defined ? 1 : 0; *out++ = static_cast<uint8_t>(p.parity.source);
        *out++ = static_cast<uint8_t>(p.stopBits.value); *out++ = p.stopBits.defined ? 1 : 0; *out++ = static_cast<uint8_t>(p.stopBits.source);
        *out++ = p.flowControl.value ? 1 : 0; *out++ = p.flowControl.defined ? 1 : 0; *out++ = static_cast<uint8_t>(p.flowControl.source);
        *out++ = static_cast<uint8_t>(p.mode.value); *out++ = p.mode.defined ? 1 : 0; *out++ = static_cast<uint8_t>(p.mode.source);
        *out++ = static_cast<uint8_t>(p.framing.value); *out++ = p.framing.defined ? 1 : 0; *out++ = static_cast<uint8_t>(p.framing.source);
    }

    const size_t bodyLength = static_cast<size_t>(out - destination);
    const uint32_t crc = scaleProfileCrc32(destination, bodyLength);
    profileWriteU32(out, crc);
    written = static_cast<size_t>(out - destination);
    return written <= SCALE_PROFILE_STORAGE_MAX;
}

// Decode one fixed-size profile record. Used in both validation and commit
// passes so the destination catalog can remain unchanged on invalid input.
inline bool deserializeScaleProfileRecord(const uint8_t*& in, ScaleProfile& p)
{
    p.id = profileReadU16(in);
    memcpy(p.manufacturer, in, sizeof(p.manufacturer)); in += sizeof(p.manufacturer);
    memcpy(p.model, in, sizeof(p.model)); in += sizeof(p.model);
    if (memchr(p.manufacturer, '\0', sizeof(p.manufacturer)) == nullptr ||
        memchr(p.model, '\0', sizeof(p.model)) == nullptr) return false;
    const uint8_t parser = *in++;
    if (parser > static_cast<uint8_t>(ParserId::SW)) return false;
    p.parser = static_cast<ParserId>(parser);
    if (!profileReadBool(*in++, p.parserDefined)) return false;

    p.baud.value = profileReadU32(in);
    if (!profileReadBool(*in++, p.baud.defined)) return false;
    if (*in > static_cast<uint8_t>(ProfileValueSource::MANUFACTURER_DEFAULT)) return false;
    p.baud.source = static_cast<ProfileValueSource>(*in++);
    return profileReadField(in, p.dataBits) &&
        profileReadField(in, p.parity) &&
        profileReadField(in, p.stopBits) &&
        profileReadField(in, p.flowControl) &&
        profileReadField(in, p.mode) &&
        profileReadField(in, p.framing) &&
        profileValueValid(p.baud) &&
        scaleProfileValid(p);
}

// Validate a serialized catalog without materializing the complete profile
// set. Used by reset recovery to identify the bank the loader can actually use.
inline bool validateScaleProfileSetPayload(const uint8_t* source, size_t length,
                                           uint32_t& generation,
                                           uint8_t& count,
                                           uint16_t& selectedId)
{
    generation = 0;
    count = 0;
    selectedId = 0;
    if (source == nullptr || length < SCALE_PROFILE_STORAGE_HEADER_BYTES +
            SCALE_PROFILE_STORAGE_CRC_BYTES ||
        length > SCALE_PROFILE_STORAGE_MAX) return false;

    if (source[0] != 'S' || source[1] != 'P' || source[2] != 'R' ||
        source[3] != 'F' || source[4] != SCALE_PROFILE_STORAGE_VERSION)
        return false;
    const uint8_t candidateCount = source[5];
    if (candidateCount == 0 || candidateCount > SCALE_PROFILE_CAPACITY) return false;
    const size_t expected = SCALE_PROFILE_STORAGE_HEADER_BYTES +
        static_cast<size_t>(candidateCount) * SCALE_PROFILE_RECORD_BYTES +
        SCALE_PROFILE_STORAGE_CRC_BYTES;
    if (length != expected) return false;

    const uint32_t storedCrc = static_cast<uint32_t>(source[length - 4]) |
        (static_cast<uint32_t>(source[length - 3]) << 8) |
        (static_cast<uint32_t>(source[length - 2]) << 16) |
        (static_cast<uint32_t>(source[length - 1]) << 24);
    if (storedCrc != scaleProfileCrc32(source, length - 4)) return false;

    const uint8_t* header = source + 6;
    const uint16_t candidateSelectedId = profileReadU16(header);
    const uint32_t candidateGeneration = profileReadU32(header);
    if (candidateSelectedId == 0 || candidateGeneration == 0) return false;

    uint16_t ids[SCALE_PROFILE_CAPACITY] = {};
    bool selectedFound = false;
    const uint8_t* validation = source + SCALE_PROFILE_STORAGE_HEADER_BYTES;
    for (uint8_t i = 0; i < candidateCount; ++i) {
        ScaleProfile profile = {};
        if (!deserializeScaleProfileRecord(validation, profile)) return false;
        ids[i] = profile.id;
        if (profile.id == candidateSelectedId) selectedFound = true;
        for (uint8_t j = 0; j < i; ++j)
            if (ids[j] == profile.id) return false;
    }
    if (!selectedFound ||
        static_cast<size_t>(validation - source) != length - SCALE_PROFILE_STORAGE_CRC_BYTES)
        return false;

    generation = candidateGeneration;
    count = candidateCount;
    selectedId = candidateSelectedId;
    return true;
}

// Validate the complete payload first, then decode it into destination.
// This two-pass approach preserves the transactional contract without placing
// a second full ScaleProfileSet (about 1.4 KB) on the APPLICATION stack.
inline bool deserializeScaleProfileSetInto(const uint8_t* source, size_t length,
                                           ScaleProfileSet& destination,
                                           uint32_t& generation)
{
    uint8_t count = 0;
    uint16_t selectedId = 0;
    uint32_t candidateGeneration = 0;
    if (!validateScaleProfileSetPayload(source, length, candidateGeneration,
                                        count, selectedId)) {
        generation = 0;
        return false;
    }

    destination.count = count;
    destination.selectedId = selectedId;
    const uint8_t* decoded = source + SCALE_PROFILE_STORAGE_HEADER_BYTES;
    for (uint8_t i = 0; i < count; ++i)
        deserializeScaleProfileRecord(decoded, destination.profiles[i]);

    generation = candidateGeneration;
    return true;
}

// Public deserializer shares the same transactional implementation.
inline bool deserializeScaleProfileSet(const uint8_t* source, size_t length,
                                       ScaleProfileSet& set,
                                       uint32_t& generation)
{
    return deserializeScaleProfileSetInto(source, length, set, generation);
}

} // namespace scaleprinter
