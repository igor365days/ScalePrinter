#pragma once

#include <stdint.h>

namespace scaleprinter {

enum class ScaleProfileId : uint8_t {
    CAS_PRII,
    CAS_DBH,
    CAS_DBIIE,
    CAS_HDI,
    CAS_SW
};

enum class ScaleParity : uint8_t { NONE, EVEN, ODD };
enum class ScaleStopBits : uint8_t { ONE, TWO };

enum class ScaleTransmissionMode : uint8_t {
    UNKNOWN,
    STABLE,
    REQUEST,
    CONTINUOUS
};

enum class ScaleFraming : uint8_t {
    UNKNOWN,
    CRLF_THREE_LINES_MIDDLE_WEIGHT,
    CRLF_LINE,
    PRII_REQUEST_15_BYTE
};

struct ScaleProfileDefinition {
    ScaleProfileId id;
    const char* key;
    const char* manufacturer;
    const char* model;
    const char* parser;
    uint32_t baud;
    uint8_t dataBits;
    char parity;
    uint8_t stopBits;
    bool flowControl;
    ScaleTransmissionMode defaultMode;
    ScaleFraming defaultFraming;
    bool requestModeSupported;
};

// Defaults are deliberately limited to facts present in the project sources.
// HDI transmission/framing and SW transmission/framing remain UNKNOWN.
static const ScaleProfileDefinition SCALE_PROFILE_CATALOG[] = {
    { ScaleProfileId::CAS_PRII, "cas_pr2", "CAS", "PR-II", "PRII",
      9600, 8, 'N', 1, false, ScaleTransmissionMode::STABLE,
      ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT, true },
    { ScaleProfileId::CAS_DBH, "cas_dbh", "CAS", "DB-H", "DBH",
      9600, 8, 'N', 1, false, ScaleTransmissionMode::STABLE,
      ScaleFraming::CRLF_LINE, false },
    { ScaleProfileId::CAS_DBIIE, "cas_dbii_e", "CAS", "DBII-E", "DBIIE",
      9600, 8, 'N', 1, false, ScaleTransmissionMode::STABLE,
      ScaleFraming::CRLF_LINE, false },
    { ScaleProfileId::CAS_HDI, "cas_hdi", "CAS", "HDI", "HDI",
      9600, 8, 'N', 1, false, ScaleTransmissionMode::UNKNOWN,
      ScaleFraming::UNKNOWN, false },
    { ScaleProfileId::CAS_SW, "cas_sw", "CAS", "SW", "SW",
      9600, 8, 'N', 1, false, ScaleTransmissionMode::UNKNOWN,
      ScaleFraming::UNKNOWN, false }
};

static const uint8_t SCALE_PROFILE_COUNT =
    sizeof(SCALE_PROFILE_CATALOG) / sizeof(SCALE_PROFILE_CATALOG[0]);

inline const ScaleProfileDefinition* findScaleProfile(const char* key)
{
    if (key == nullptr) return nullptr;
    for (uint8_t i = 0; i < SCALE_PROFILE_COUNT; ++i) {
        const char* a = SCALE_PROFILE_CATALOG[i].key;
        const char* b = key;
        while (*a && *b && *a == *b) { ++a; ++b; }
        if (*a == '\0' && *b == '\0') return &SCALE_PROFILE_CATALOG[i];
    }
    return nullptr;
}

inline bool isScaleProfileConfigured(ScaleTransmissionMode mode,
                                     ScaleFraming framing)
{
    return mode != ScaleTransmissionMode::UNKNOWN &&
           framing != ScaleFraming::UNKNOWN;
}

} // namespace scaleprinter
