#pragma once

#include <stdint.h>
#include "scale_profile_catalog.h"
#include "scale_weight_parser.h"

namespace scaleprinter {

struct ScaleApplicationConfig {
    uint8_t version;
    ScaleProfileId profileId;
    ScaleTransmissionMode mode;
    ScaleFraming framing;
    uint32_t baudRate;
    uint8_t dataBits;
    ScaleParity parity;
    ScaleStopBits stopBits;
    bool flowControl;
    bool enabled;
};

inline ScaleApplicationConfig defaultScaleApplicationConfig()
{
    ScaleApplicationConfig config = {};
    config.version = 1;
    config.profileId = ScaleProfileId::CAS_PRII;
    config.mode = ScaleTransmissionMode::STABLE;
    config.framing = ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT;
    config.baudRate = 9600;
    config.dataBits = 8;
    config.parity = ScaleParity::NONE;
    config.stopBits = ScaleStopBits::ONE;
    config.flowControl = false;
    config.enabled = true;
    return config;
}

inline ParserId parserForProfile(ScaleProfileId profile)
{
    switch (profile) {
        case ScaleProfileId::CAS_PRII: return ParserId::PRII;
        case ScaleProfileId::CAS_DBH: return ParserId::DBH;
        case ScaleProfileId::CAS_DBIIE: return ParserId::DBIIE;
        case ScaleProfileId::CAS_HDI: return ParserId::HDI;
        case ScaleProfileId::CAS_SW: return ParserId::SW;
        default: return ParserId::PRII;
    }
}

inline bool validateScaleApplicationConfig(const ScaleApplicationConfig& config)
{
    if (config.version != 1 || config.baudRate < 300 ||
        config.baudRate > 115200 || config.dataBits != 8 ||
        config.parity != ScaleParity::NONE ||
        config.stopBits != ScaleStopBits::ONE ||
        config.flowControl) {
        return false;
    }

    if (static_cast<uint8_t>(config.profileId) >= SCALE_PROFILE_COUNT ||
        static_cast<uint8_t>(config.mode) >
            static_cast<uint8_t>(ScaleTransmissionMode::CONTINUOUS) ||
        static_cast<uint8_t>(config.framing) >
            static_cast<uint8_t>(ScaleFraming::PRII_REQUEST_15_BYTE))
        return false;

    const ScaleProfileDefinition* profile =
        &SCALE_PROFILE_CATALOG[static_cast<uint8_t>(config.profileId)];
    if (config.mode == ScaleTransmissionMode::REQUEST &&
        (!profile->requestModeSupported ||
         config.profileId != ScaleProfileId::CAS_PRII ||
         config.framing != ScaleFraming::PRII_REQUEST_15_BYTE)) return false;

    if (config.enabled &&
        (config.mode == ScaleTransmissionMode::UNKNOWN ||
         config.framing == ScaleFraming::UNKNOWN)) return false;

    if (config.mode != ScaleTransmissionMode::REQUEST &&
        config.framing == ScaleFraming::PRII_REQUEST_15_BYTE) return false;

    if (config.framing == ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT &&
        (config.profileId != ScaleProfileId::CAS_PRII ||
         config.mode != ScaleTransmissionMode::STABLE)) return false;

    return true;
}

} // namespace scaleprinter
