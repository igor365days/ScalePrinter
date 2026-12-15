#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "scale_profile_storage.h"

// COMMON provides these functions in the firmware composition.
#ifndef COMMON_APP_STORAGE_READ_RESULT_DEFINED
#define COMMON_APP_STORAGE_READ_RESULT_DEFINED
enum class CommonAppStorageReadResult : uint8_t
{
    OK,
    NOT_FOUND,
    ERROR,
    BUFFER_TOO_SMALL
};
#endif
CommonAppStorageReadResult commonAppStorageReadResult(
    const char* key, void* destination, size_t capacity, size_t& actualLength);
bool commonAppStorageWrite(const char* key, const void* source, size_t length);
bool commonAppStorageRemove(const char* key);

namespace scaleprinter {

enum class ScaleProfileLoadResult : uint8_t
{
    OK,
    NOT_FOUND,
    INVALID_DATA,
    STORAGE_ERROR
};

enum class ScaleProfileSaveStage : uint8_t
{
    NONE,
    INVALID_ARGUMENT,
    SERIALIZE,
    BANK_WRITE,
    BANK_READBACK,
    BANK_VERIFY,
    ACTIVE_MARKER
};

inline const char* scaleProfileSaveStageText(ScaleProfileSaveStage stage)
{
    switch (stage) {
        case ScaleProfileSaveStage::INVALID_ARGUMENT: return "invalid-argument";
        case ScaleProfileSaveStage::SERIALIZE: return "serialize";
        case ScaleProfileSaveStage::BANK_WRITE: return "bank-write";
        case ScaleProfileSaveStage::BANK_READBACK: return "bank-readback";
        case ScaleProfileSaveStage::BANK_VERIFY: return "bank-verify";
        case ScaleProfileSaveStage::ACTIVE_MARKER: return "active-marker";
        default: return "none";
    }
}

static const char SCALE_PROFILE_BANK_A_KEY[] = "sp_prof_a";
static const char SCALE_PROFILE_BANK_B_KEY[] = "sp_prof_b";
static const char SCALE_PROFILE_ACTIVE_KEY[] = "sp_active";

inline const char* scaleProfileBankKey(uint8_t bank)
{
    return bank == 0 ? SCALE_PROFILE_BANK_A_KEY : SCALE_PROFILE_BANK_B_KEY;
}

// Load the committed bank. If its payload is corrupt, try the other bank.
// The caller supplies one bounded scratch buffer to avoid hidden allocations.
inline ScaleProfileLoadResult loadScaleProfileSet(
    ScaleProfileSet& destination, uint8_t* scratch, size_t scratchCapacity,
    uint32_t& generation, uint8_t& activeBank)
{
    generation = 0;
    activeBank = 0;
    if (scratch == nullptr || scratchCapacity < SCALE_PROFILE_STORAGE_MAX)
        return ScaleProfileLoadResult::STORAGE_ERROR;

    uint8_t marker = 0;
    size_t markerLength = 0;
    const CommonAppStorageReadResult markerResult = commonAppStorageReadResult(
        SCALE_PROFILE_ACTIVE_KEY, &marker, sizeof(marker), markerLength);
    if (markerResult == CommonAppStorageReadResult::ERROR)
        return ScaleProfileLoadResult::STORAGE_ERROR;
    const bool markerValid = markerResult == CommonAppStorageReadResult::OK
        && markerLength == sizeof(marker) && marker <= 1;
    const uint8_t preferredBank = markerValid ? marker : 0;

    bool foundInvalidData = markerResult == CommonAppStorageReadResult::BUFFER_TOO_SMALL
        || (markerResult == CommonAppStorageReadResult::OK && !markerValid);
    for (uint8_t attempt = 0; attempt < 2; ++attempt) {
        const uint8_t bank = attempt == 0 ? preferredBank
                                         : static_cast<uint8_t>(preferredBank ^ 1);
        size_t length = 0;
        const CommonAppStorageReadResult readResult = commonAppStorageReadResult(
            scaleProfileBankKey(bank), scratch, scratchCapacity, length);
        if (readResult == CommonAppStorageReadResult::NOT_FOUND) continue;
        if (readResult == CommonAppStorageReadResult::ERROR)
            return ScaleProfileLoadResult::STORAGE_ERROR;
        if (readResult == CommonAppStorageReadResult::BUFFER_TOO_SMALL) {
            foundInvalidData = true;
            continue;
        }

        uint32_t candidateGeneration = 0;
        if (!deserializeScaleProfileSetInto(scratch, length, destination,
                                            candidateGeneration)) {
            foundInvalidData = true;
            continue;
        }
        generation = candidateGeneration;
        activeBank = bank;
        return ScaleProfileLoadResult::OK;
    }
    return foundInvalidData ? ScaleProfileLoadResult::INVALID_DATA
                            : ScaleProfileLoadResult::NOT_FOUND;
}

// Write inactive bank, read it back and verify the exact serialized CRC,
// then atomically switch the one-byte active-bank marker. A failed write or
// verification leaves the previous marker untouched.
inline bool saveScaleProfileSet(const ScaleProfileSet& source,
                                uint8_t* scratch, size_t scratchCapacity,
                                uint32_t currentGeneration, uint8_t currentBank,
                                uint32_t& savedGeneration, uint8_t& savedBank,
                                ScaleProfileSaveStage* failedStage = nullptr)
{
    if (failedStage != nullptr) *failedStage = ScaleProfileSaveStage::NONE;
    savedGeneration = currentGeneration;
    savedBank = currentBank;
    if (scratch == nullptr || scratchCapacity < SCALE_PROFILE_STORAGE_MAX ||
        currentBank > 1) {
        if (failedStage != nullptr) *failedStage = ScaleProfileSaveStage::INVALID_ARGUMENT;
        return false;
    }

    uint32_t nextGeneration = currentGeneration + 1;
    if (nextGeneration == 0) nextGeneration = 1;
    const uint8_t targetBank = currentGeneration == 0
        ? 0 : static_cast<uint8_t>(currentBank ^ 1);

    size_t encodedLength = 0;
    if (!serializeScaleProfileSet(source, nextGeneration, scratch,
                                  scratchCapacity, encodedLength)) {
        if (failedStage != nullptr) *failedStage = ScaleProfileSaveStage::SERIALIZE;
        return false;
    }
    const uint32_t expectedCrc = scaleProfileCrc32(scratch, encodedLength - 4);

    if (!commonAppStorageWrite(scaleProfileBankKey(targetBank), scratch,
                               encodedLength)) {
        if (failedStage != nullptr) *failedStage = ScaleProfileSaveStage::BANK_WRITE;
        return false;
    }

    size_t verifiedLength = 0;
    const CommonAppStorageReadResult verifyResult = commonAppStorageReadResult(
        scaleProfileBankKey(targetBank), scratch, scratchCapacity, verifiedLength);
    if (verifyResult != CommonAppStorageReadResult::OK ||
        verifiedLength != encodedLength) {
        if (failedStage != nullptr) *failedStage = ScaleProfileSaveStage::BANK_READBACK;
        return false;
    }

    const uint32_t verifiedBodyCrc =
        scaleProfileCrc32(scratch, verifiedLength - SCALE_PROFILE_STORAGE_CRC_BYTES);
    const size_t crcOffset = verifiedLength - SCALE_PROFILE_STORAGE_CRC_BYTES;
    const uint32_t storedReadbackCrc =
        static_cast<uint32_t>(scratch[crcOffset]) |
        (static_cast<uint32_t>(scratch[crcOffset + 1]) << 8) |
        (static_cast<uint32_t>(scratch[crcOffset + 2]) << 16) |
        (static_cast<uint32_t>(scratch[crcOffset + 3]) << 24);
    if (verifiedBodyCrc != expectedCrc ||
        storedReadbackCrc != verifiedBodyCrc) {
        if (failedStage != nullptr) *failedStage = ScaleProfileSaveStage::BANK_VERIFY;
        return false;
    }

    uint8_t marker = targetBank;
    if (!commonAppStorageWrite(SCALE_PROFILE_ACTIVE_KEY, &marker,
                               sizeof(marker))) {
        if (failedStage != nullptr) *failedStage = ScaleProfileSaveStage::ACTIVE_MARKER;
        return false;
    }

    savedGeneration = nextGeneration;
    savedBank = targetBank;
    return true;
}

} // namespace scaleprinter
