#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "scale_profile_catalog.h"
#include "scale_weight_parser.h"

namespace scaleprinter {

static const uint8_t SCALE_PROFILE_CAPACITY = 20;
static const size_t SCALE_PROFILE_MANUFACTURER_MAX = 15;
static const size_t SCALE_PROFILE_MODEL_MAX = 23;

enum class ProfileValueSource : uint8_t {
    UNKNOWN = 0,
    PROFILE = 1,
    MANUFACTURER_DEFAULT = 2
};

template <typename T>
struct ProfileValue {
    T value;
    bool defined;
    ProfileValueSource source;
};

struct ScaleProfile {
    uint16_t id;
    char manufacturer[SCALE_PROFILE_MANUFACTURER_MAX + 1];
    char model[SCALE_PROFILE_MODEL_MAX + 1];
    ParserId parser;
    bool parserDefined;
    ProfileValue<uint32_t> baud;
    ProfileValue<uint8_t> dataBits;
    ProfileValue<ScaleParity> parity;
    ProfileValue<ScaleStopBits> stopBits;
    ProfileValue<bool> flowControl;
    ProfileValue<ScaleTransmissionMode> mode;
    ProfileValue<ScaleFraming> framing;
};

struct ScaleProfileSet {
    uint8_t count;
    uint16_t selectedId;
    ScaleProfile profiles[SCALE_PROFILE_CAPACITY];
};

inline bool profileTextValid(const char* value, size_t capacity)
{
    if (value == nullptr || capacity < 2 || value[0] == '\0') return false;
    for (size_t i = 0; i < capacity; ++i) {
        if (value[i] == '\0') return i > 0;
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (c < 0x20 || c == 0x7F) return false;
    }
    return false;
}

inline bool profileValueSourceValid(bool defined, ProfileValueSource source)
{
    if (source != ProfileValueSource::UNKNOWN &&
        source != ProfileValueSource::PROFILE &&
        source != ProfileValueSource::MANUFACTURER_DEFAULT) return false;
    return defined ? source != ProfileValueSource::UNKNOWN
                   : source == ProfileValueSource::UNKNOWN;
}

template <typename T>
inline bool profileValueValid(const ProfileValue<T>& field)
{
    return profileValueSourceValid(field.defined, field.source);
}

inline bool scaleProfileIdentityValid(const ScaleProfile& profile)
{
    return profile.id != 0 &&
        profileTextValid(profile.manufacturer, sizeof(profile.manufacturer)) &&
        profileTextValid(profile.model, sizeof(profile.model)) &&
        static_cast<uint8_t>(profile.parser) <= static_cast<uint8_t>(ParserId::SW) &&
        profile.parserDefined;
}

inline bool scaleProfileValid(const ScaleProfile& profile)
{
    if (!scaleProfileIdentityValid(profile)) return false;

    if (!profileValueValid(profile.baud) ||
        !profileValueValid(profile.dataBits) ||
        !profileValueValid(profile.parity) ||
        !profileValueValid(profile.stopBits) ||
        !profileValueValid(profile.flowControl) ||
        !profileValueValid(profile.mode) ||
        !profileValueValid(profile.framing)) return false;

    if (profile.baud.defined &&
        (profile.baud.value < 300 || profile.baud.value > 115200)) return false;
    if (profile.dataBits.defined &&
        profile.dataBits.value != 7 && profile.dataBits.value != 8) return false;
    if (static_cast<uint8_t>(profile.parity.value) >
        static_cast<uint8_t>(ScaleParity::ODD)) return false;
    if (static_cast<uint8_t>(profile.stopBits.value) >
        static_cast<uint8_t>(ScaleStopBits::TWO)) return false;
    if (static_cast<uint8_t>(profile.mode.value) >
        static_cast<uint8_t>(ScaleTransmissionMode::CONTINUOUS)) return false;
    if (static_cast<uint8_t>(profile.framing.value) >
        static_cast<uint8_t>(ScaleFraming::PRII_REQUEST_15_BYTE)) return false;

    if (profile.mode.defined) {
        const ScaleTransmissionMode mode = profile.mode.value;
        if (mode == ScaleTransmissionMode::UNKNOWN) return false;
        if (static_cast<uint8_t>(mode) > static_cast<uint8_t>(ScaleTransmissionMode::CONTINUOUS))
            return false;
        if (mode == ScaleTransmissionMode::REQUEST &&
            (profile.parser != ParserId::PRII ||
             !profile.framing.defined ||
             profile.framing.value != ScaleFraming::PRII_REQUEST_15_BYTE))
            return false;
        if (mode == ScaleTransmissionMode::STABLE &&
            (!profile.framing.defined || profile.framing.value == ScaleFraming::UNKNOWN ||
             profile.framing.value == ScaleFraming::PRII_REQUEST_15_BYTE))
            return false;
        if (mode == ScaleTransmissionMode::CONTINUOUS &&
            (!profile.framing.defined || profile.framing.value == ScaleFraming::UNKNOWN ||
             profile.framing.value == ScaleFraming::PRII_REQUEST_15_BYTE))
            return false;
    }
    if (profile.framing.defined &&
        profile.framing.value == ScaleFraming::UNKNOWN) return false;
    if (profile.framing.defined &&
        profile.framing.value == ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT &&
        (profile.parser != ParserId::PRII || !profile.mode.defined ||
         profile.mode.value != ScaleTransmissionMode::STABLE)) return false;
    return true;
}

inline bool scaleProfileSetValid(const ScaleProfileSet& set)
{
    if (set.count == 0 || set.count > SCALE_PROFILE_CAPACITY ||
        set.selectedId == 0) return false;

    bool selectedFound = false;
    for (uint8_t i = 0; i < set.count; ++i) {
        if (!scaleProfileValid(set.profiles[i])) return false;
        if (set.profiles[i].id == set.selectedId) selectedFound = true;
        for (uint8_t j = 0; j < i; ++j) {
            if (set.profiles[i].id == set.profiles[j].id) return false;
        }
    }
    return selectedFound;
}

inline ProfileValue<uint32_t> profileDefaultBaud(uint32_t value)
{
    ProfileValue<uint32_t> field = {value, true, ProfileValueSource::MANUFACTURER_DEFAULT};
    return field;
}

inline ProfileValue<uint8_t> profileDefaultDataBits(uint8_t value)
{
    ProfileValue<uint8_t> field = {value, true, ProfileValueSource::MANUFACTURER_DEFAULT};
    return field;
}

inline ProfileValue<ScaleParity> profileDefaultParity(ScaleParity value)
{
    ProfileValue<ScaleParity> field = {value, true, ProfileValueSource::MANUFACTURER_DEFAULT};
    return field;
}

inline ProfileValue<ScaleStopBits> profileDefaultStopBits(ScaleStopBits value)
{
    ProfileValue<ScaleStopBits> field = {value, true, ProfileValueSource::MANUFACTURER_DEFAULT};
    return field;
}

inline ProfileValue<bool> profileDefaultFlowControl(bool value)
{
    ProfileValue<bool> field = {value, true, ProfileValueSource::MANUFACTURER_DEFAULT};
    return field;
}

inline ProfileValue<ScaleTransmissionMode> profileDefaultMode(ScaleTransmissionMode value)
{
    ProfileValue<ScaleTransmissionMode> field = {value, value != ScaleTransmissionMode::UNKNOWN,
        value == ScaleTransmissionMode::UNKNOWN ? ProfileValueSource::UNKNOWN : ProfileValueSource::MANUFACTURER_DEFAULT};
    return field;
}

inline ProfileValue<ScaleFraming> profileDefaultFraming(ScaleFraming value)
{
    ProfileValue<ScaleFraming> field = {value, value != ScaleFraming::UNKNOWN,
        value == ScaleFraming::UNKNOWN ? ProfileValueSource::UNKNOWN : ProfileValueSource::MANUFACTURER_DEFAULT};
    return field;
}

inline bool makePresetScaleProfile(uint16_t id, ScaleProfileId presetId,
                                   ScaleProfile& profile)
{
    if (id == 0 || static_cast<uint8_t>(presetId) >= SCALE_PROFILE_COUNT) return false;
    const ScaleProfileDefinition& preset = SCALE_PROFILE_CATALOG[static_cast<uint8_t>(presetId)];
    memset(&profile, 0, sizeof(profile));
    profile.id = id;
    strncpy(profile.manufacturer, preset.manufacturer, sizeof(profile.manufacturer) - 1);
    strncpy(profile.model, preset.model, sizeof(profile.model) - 1);
    switch (presetId) {
        case ScaleProfileId::CAS_PRII: profile.parser = ParserId::PRII; break;
        case ScaleProfileId::CAS_DBH: profile.parser = ParserId::DBH; break;
        case ScaleProfileId::CAS_DBIIE: profile.parser = ParserId::DBIIE; break;
        case ScaleProfileId::CAS_HDI: profile.parser = ParserId::HDI; break;
        case ScaleProfileId::CAS_SW: profile.parser = ParserId::SW; break;
        default: return false;
    }
    profile.parserDefined = true;
    profile.baud = profileDefaultBaud(preset.baud);
    profile.dataBits = profileDefaultDataBits(preset.dataBits);
    profile.parity = profileDefaultParity(ScaleParity::NONE);
    profile.stopBits = profileDefaultStopBits(ScaleStopBits::ONE);
    profile.flowControl = profileDefaultFlowControl(preset.flowControl);
    profile.mode = profileDefaultMode(preset.defaultMode);
    profile.framing = profileDefaultFraming(preset.defaultFraming);
    return scaleProfileValid(profile);
}

inline int8_t findScaleProfileIndex(const ScaleProfileSet& set, uint16_t id)
{
    for (uint8_t i = 0; i < set.count; ++i)
        if (set.profiles[i].id == id) return static_cast<int8_t>(i);
    return -1;
}

inline bool addScaleProfile(ScaleProfileSet& set, const ScaleProfile& profile)
{
    if (set.count > SCALE_PROFILE_CAPACITY ||
        (set.count == 0 ? set.selectedId != 0 : !scaleProfileSetValid(set)) ||
        set.count >= SCALE_PROFILE_CAPACITY || !scaleProfileValid(profile) ||
        findScaleProfileIndex(set, profile.id) >= 0) return false;
    set.profiles[set.count++] = profile;
    if (set.selectedId == 0) set.selectedId = profile.id;
    return scaleProfileSetValid(set);
}

inline bool selectScaleProfile(ScaleProfileSet& set, uint16_t id)
{
    if (!scaleProfileSetValid(set) || findScaleProfileIndex(set, id) < 0)
        return false;
    set.selectedId = id;
    return true;
}

inline bool deleteScaleProfile(ScaleProfileSet& set, uint16_t id)
{
    if (!scaleProfileSetValid(set) || set.count <= 1) return false;
    const int8_t found = findScaleProfileIndex(set, id);
    if (found < 0) return false;
    const uint8_t index = static_cast<uint8_t>(found);
    for (uint8_t i = index; i + 1 < set.count; ++i)
        set.profiles[i] = set.profiles[i + 1];
    memset(&set.profiles[set.count - 1], 0, sizeof(ScaleProfile));
    --set.count;
    if (set.selectedId == id) set.selectedId = set.profiles[0].id;
    return scaleProfileSetValid(set);
}

inline bool makeDefaultScaleProfileSet(ScaleProfileSet& set)
{
    memset(&set, 0, sizeof(set));
    set.count = SCALE_PROFILE_COUNT;
    set.selectedId = 1;
    for (uint8_t i = 0; i < SCALE_PROFILE_COUNT; ++i) {
        if (!makePresetScaleProfile(static_cast<uint16_t>(i + 1),
                static_cast<ScaleProfileId>(i), set.profiles[i])) return false;
    }
    return scaleProfileSetValid(set);
}

} // namespace scaleprinter
