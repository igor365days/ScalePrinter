#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "scale_profile_model.h"

namespace scaleprinter {

// Mailbox payloads: select/delete = decimal ID; add = preset index;
// set = ID|field|value. Fields: manufacturer, model, parser, baud, data,
// parity, stop, flow, mode, framing.
inline bool profileEditorParseU32(const char* text, size_t length,
                                  uint32_t minimum, uint32_t maximum,
                                  uint32_t& value)
{
    if (text == nullptr || length == 0 || minimum > maximum) return false;
    uint32_t parsed = 0;
    for (size_t i = 0; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        const uint8_t digit = static_cast<uint8_t>(text[i] - '0');
        if (parsed > maximum / 10U ||
            (parsed == maximum / 10U && digit > maximum % 10U)) return false;
        parsed = parsed * 10U + digit;
    }
    if (parsed < minimum) return false;
    value = parsed;
    return true;
}

inline bool profileEditorEqual(const char* value, size_t length, const char* expected)
{
    return strlen(expected) == length && memcmp(value, expected, length) == 0;
}

inline bool profileEditorSetText(char* destination, size_t capacity,
                                 const char* value, size_t length)
{
    if (value == nullptr || length == 0 || length >= capacity) return false;
    for (size_t i = 0; i < length; ++i) {
        const uint8_t c = static_cast<uint8_t>(value[i]);
        if (c < 0x20 || c == 0x7F || value[i] == '|') return false;
    }
    memcpy(destination, value, length);
    destination[length] = '\0';
    return true;
}

inline bool profileEditorSetValue(ScaleProfile& profile,
                                  const char* field, size_t fieldLength,
                                  const char* value, size_t valueLength)
{
    uint32_t number = 0;
    if (profileEditorEqual(field, fieldLength, "manufacturer"))
        return profileEditorSetText(profile.manufacturer, sizeof(profile.manufacturer), value, valueLength);
    if (profileEditorEqual(field, fieldLength, "model"))
        return profileEditorSetText(profile.model, sizeof(profile.model), value, valueLength);
    if (profileEditorEqual(field, fieldLength, "mode-framing")) {
        size_t separator = 0;
        while (separator < valueLength && value[separator] != ',') ++separator;
        uint32_t mode = 0, framing = 0;
        if (separator == valueLength ||
            !profileEditorParseU32(value, separator, 1,
                static_cast<uint8_t>(ScaleTransmissionMode::REQUEST), mode) ||
            !profileEditorParseU32(value + separator + 1,
                valueLength - separator - 1, 1,
                static_cast<uint8_t>(ScaleFraming::PRII_REQUEST_15_BYTE), framing))
            return false;
        ScaleProfile candidate = profile;
        candidate.mode.value = static_cast<ScaleTransmissionMode>(mode);
        candidate.mode.defined = true;
        candidate.mode.source = ProfileValueSource::PROFILE;
        candidate.framing.value = static_cast<ScaleFraming>(framing);
        candidate.framing.defined = true;
        candidate.framing.source = ProfileValueSource::PROFILE;
        if (!scaleProfileValid(candidate)) return false;
        profile = candidate;
        return true;
    }
    if (!profileEditorParseU32(value, valueLength, 0, 115200, number)) return false;

    if (profileEditorEqual(field, fieldLength, "parser")) {
        if (number >= SCALE_PROFILE_COUNT) return false;
        profile.parser = static_cast<ParserId>(number);
        profile.parserDefined = true;
    } else if (profileEditorEqual(field, fieldLength, "baud")) {
        if (number < 300) return false;
        profile.baud.value = number; profile.baud.defined = true;
        profile.baud.source = ProfileValueSource::PROFILE;
    } else if (profileEditorEqual(field, fieldLength, "data")) {
        if (number != 7 && number != 8) return false;
        profile.dataBits.value = static_cast<uint8_t>(number); profile.dataBits.defined = true;
        profile.dataBits.source = ProfileValueSource::PROFILE;
    } else if (profileEditorEqual(field, fieldLength, "parity")) {
        if (number > static_cast<uint8_t>(ScaleParity::ODD)) return false;
        profile.parity.value = static_cast<ScaleParity>(number); profile.parity.defined = true;
        profile.parity.source = ProfileValueSource::PROFILE;
    } else if (profileEditorEqual(field, fieldLength, "stop")) {
        if (number < 1 || number > 2) return false;
        profile.stopBits.value = static_cast<ScaleStopBits>(number - 1); profile.stopBits.defined = true;
        profile.stopBits.source = ProfileValueSource::PROFILE;
    } else if (profileEditorEqual(field, fieldLength, "flow")) {
        if (number > 1) return false;
        profile.flowControl.value = number != 0; profile.flowControl.defined = true;
        profile.flowControl.source = ProfileValueSource::PROFILE;
    } else if (profileEditorEqual(field, fieldLength, "mode")) {
        if (number < 1 || number > static_cast<uint8_t>(ScaleTransmissionMode::CONTINUOUS)) return false;
        profile.mode.value = static_cast<ScaleTransmissionMode>(number); profile.mode.defined = true;
        profile.mode.source = ProfileValueSource::PROFILE;
    } else if (profileEditorEqual(field, fieldLength, "framing")) {
        if (number < 1 || number > static_cast<uint8_t>(ScaleFraming::PRII_REQUEST_15_BYTE)) return false;
        profile.framing.value = static_cast<ScaleFraming>(number); profile.framing.defined = true;
        profile.framing.source = ProfileValueSource::PROFILE;
    } else {
        return false;
    }
    return scaleProfileValid(profile);
}

inline bool profileEditorSet(ScaleProfileSet& set, const char* payload, size_t length)
{
    if (payload == nullptr || length < 5) return false;
    size_t first = 0;
    while (first < length && payload[first] != '|') ++first;
    if (first == length) return false;
    size_t second = first + 1;
    while (second < length && payload[second] != '|') ++second;
    if (second == length || second + 1 >= length) return false;
    uint32_t id = 0;
    if (!profileEditorParseU32(payload, first, 1, 65535, id) || !scaleProfileSetValid(set)) return false;
    const int8_t index = findScaleProfileIndex(set, static_cast<uint16_t>(id));
    if (index < 0) return false;
    ScaleProfile candidate = set.profiles[static_cast<uint8_t>(index)];
    if (!profileEditorSetValue(candidate, payload + first + 1, second - first - 1,
                               payload + second + 1, length - second - 1)) return false;
    set.profiles[static_cast<uint8_t>(index)] = candidate;
    return true;
}

inline bool profileEditorUpdate(ScaleProfileSet& set,
                                 const char* payload, size_t length)
{
    if (payload == nullptr || length < 17) return false;
    size_t starts[11] = {};
    size_t lengths[11] = {};
    size_t field = 0;
    size_t start = 0;
    for (size_t i = 0; i <= length; ++i) {
        if (i == length || payload[i] == '|') {
            if (field >= 11) return false;
            starts[field] = start;
            lengths[field] = i - start;
            ++field;
            start = i + 1;
        }
    }
    if (field != 11 || !scaleProfileSetValid(set)) return false;
    uint32_t id = 0, parser = 0, baud = 0, data = 0;
    uint32_t parity = 0, stop = 0, flow = 0, mode = 0, framing = 0;
    if (!profileEditorParseU32(payload + starts[0], lengths[0], 1, 65535, id) ||
        !profileEditorParseU32(payload + starts[3], lengths[3], 0, SCALE_PROFILE_COUNT - 1, parser) ||
        !profileEditorParseU32(payload + starts[4], lengths[4], 300, 115200, baud) ||
        !profileEditorParseU32(payload + starts[5], lengths[5], 7, 8, data) ||
        !profileEditorParseU32(payload + starts[6], lengths[6], 0, 2, parity) ||
        !profileEditorParseU32(payload + starts[7], lengths[7], 1, 2, stop) ||
        !profileEditorParseU32(payload + starts[8], lengths[8], 0, 1, flow) ||
        !profileEditorParseU32(payload + starts[9], lengths[9], 1,
            static_cast<uint8_t>(ScaleTransmissionMode::CONTINUOUS), mode) ||
        !profileEditorParseU32(payload + starts[10], lengths[10], 1,
            static_cast<uint8_t>(ScaleFraming::PRII_REQUEST_15_BYTE), framing))
        return false;
    const int8_t index = findScaleProfileIndex(set, static_cast<uint16_t>(id));
    if (index < 0) return false;
    ScaleProfile candidate = set.profiles[static_cast<uint8_t>(index)];
    if (!profileEditorSetText(candidate.manufacturer, sizeof(candidate.manufacturer),
            payload + starts[1], lengths[1]) ||
        !profileEditorSetText(candidate.model, sizeof(candidate.model),
            payload + starts[2], lengths[2])) return false;
    // REQUEST mode is currently implemented by the PR-II request protocol.
    // Selecting it is an application-level choice: resolve its parser
    // automatically instead of silently falling back to STABLE in the UI.
    candidate.parser = mode == static_cast<uint8_t>(ScaleTransmissionMode::REQUEST)
        ? ParserId::PRII : static_cast<ParserId>(parser);
    candidate.parserDefined = true;
    candidate.baud.value = baud;
    candidate.baud.defined = true;
    candidate.baud.source = ProfileValueSource::PROFILE;
    candidate.dataBits.value = static_cast<uint8_t>(data);
    candidate.dataBits.defined = true;
    candidate.dataBits.source = ProfileValueSource::PROFILE;
    candidate.parity.value = static_cast<ScaleParity>(parity);
    candidate.parity.defined = true;
    candidate.parity.source = ProfileValueSource::PROFILE;
    candidate.stopBits.value = static_cast<ScaleStopBits>(stop - 1);
    candidate.stopBits.defined = true;
    candidate.stopBits.source = ProfileValueSource::PROFILE;
    candidate.flowControl.value = flow != 0;
    candidate.flowControl.defined = true;
    candidate.flowControl.source = ProfileValueSource::PROFILE;
    candidate.mode.value = static_cast<ScaleTransmissionMode>(mode);
    candidate.mode.defined = true;
    candidate.mode.source = ProfileValueSource::PROFILE;
    candidate.framing.value =
        mode == static_cast<uint8_t>(ScaleTransmissionMode::REQUEST)
            ? ScaleFraming::PRII_REQUEST_15_BYTE
            : static_cast<ScaleFraming>(framing);
    candidate.framing.defined = true;
    candidate.framing.source = ProfileValueSource::PROFILE;
    if (!scaleProfileValid(candidate)) return false;
    set.profiles[static_cast<uint8_t>(index)] = candidate;
    return true;
}

inline bool profileEditorSetMode(ScaleProfileSet& set,
                                  const char* payload, size_t length)
{
    if (payload == nullptr || length < 3 || !scaleProfileSetValid(set))
        return false;
    size_t separator = 0;
    while (separator < length && payload[separator] != '|') ++separator;
    if (separator == 0 || separator >= length - 1) return false;

    uint32_t id = 0, mode = 0;
    if (!profileEditorParseU32(payload, separator, 1, 65535, id) ||
        !profileEditorParseU32(payload + separator + 1,
            length - separator - 1,
            static_cast<uint8_t>(ScaleTransmissionMode::STABLE),
            static_cast<uint8_t>(ScaleTransmissionMode::REQUEST), mode))
        return false;

    const int8_t index = findScaleProfileIndex(set, static_cast<uint16_t>(id));
    if (index < 0) return false;

    ScaleProfile candidate = set.profiles[static_cast<uint8_t>(index)];
    const ScaleTransmissionMode selectedMode =
        static_cast<ScaleTransmissionMode>(mode);

    ScaleFraming framing = ScaleFraming::UNKNOWN;
    if (selectedMode == ScaleTransmissionMode::REQUEST) {
        // REQUEST is currently supported only by the CAS PR-II protocol.
        if (candidate.parser != ParserId::PRII) return false;
        candidate.parser = ParserId::PRII;
        framing = ScaleFraming::PRII_REQUEST_15_BYTE;
    } else {
        // Resolve the stable frame from the selected profile's parser.
        // Do not invent a framing for models whose protocol is not defined.
        switch (candidate.parser) {
            case ParserId::PRII:
                framing = ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT;
                break;
            case ParserId::DBH:
            case ParserId::DBIIE:
                framing = ScaleFraming::CRLF_LINE;
                break;
            case ParserId::HDI:
            case ParserId::SW:
            default:
                return false;
        }
    }

    candidate.mode.value = selectedMode;
    candidate.mode.defined = true;
    candidate.mode.source = ProfileValueSource::PROFILE;
    candidate.framing.value = framing;
    candidate.framing.defined = true;
    candidate.framing.source = ProfileValueSource::PROFILE;
    if (!scaleProfileValid(candidate)) return false;

    set.profiles[static_cast<uint8_t>(index)] = candidate;
    return true;
}

inline bool handleScaleProfileEditorAction(ScaleProfileSet& set,
                                           const char* action,
                                           const char* payload,
                                           size_t length)
{
    if (action == nullptr || (length > 0 && payload == nullptr) ||
        length > 191 || !scaleProfileSetValid(set)) return false;
    uint32_t value = 0;
    if (strcmp(action, "profile-select") == 0 || strcmp(action, "profile-delete") == 0) {
        if (!profileEditorParseU32(payload, length, 1, 65535, value)) return false;
        return strcmp(action, "profile-select") == 0
            ? selectScaleProfile(set, static_cast<uint16_t>(value))
            : deleteScaleProfile(set, static_cast<uint16_t>(value));
    }
    if (strcmp(action, "profile-add") == 0) {
        if (!profileEditorParseU32(payload, length, 0, SCALE_PROFILE_COUNT - 1, value) ||
            set.count >= SCALE_PROFILE_CAPACITY) return false;
        uint16_t id = 1;
        while (findScaleProfileIndex(set, id) >= 0 && id < 65535) ++id;
        if (findScaleProfileIndex(set, id) >= 0) return false;
        ScaleProfile profile = {};
        return makePresetScaleProfile(id, static_cast<ScaleProfileId>(value), profile) &&
               addScaleProfile(set, profile) && selectScaleProfile(set, id);
    }
    if (strcmp(action, "profile-mode") == 0) return profileEditorSetMode(set, payload, length);\n    if (strcmp(action, "profile-update") == 0) return profileEditorUpdate(set, payload, length);
    return strcmp(action, "profile-set") == 0 && profileEditorSet(set, payload, length);
}

} // namespace scaleprinter
