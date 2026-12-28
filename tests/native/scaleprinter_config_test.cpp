#include <cassert>
#include "../../applications/scaleprinter/scale_application_config.h"
#include "../../applications/scaleprinter/scale_profile_model.h"
#include "../../applications/scaleprinter/scale_profile_editor.h"
#include "../../applications/scaleprinter/scale_profile_repository.h"

using namespace scaleprinter;

static const size_t FAKE_STORAGE_BLOB_CAPACITY = 4096;

struct FakeStorageEntry {
    const char* key;
    uint8_t bytes[FAKE_STORAGE_BLOB_CAPACITY];
    size_t length;
    bool present;
};

static FakeStorageEntry fakeStorage[3] = {};
static const char* fakeStorageFailWriteKey = nullptr;

static int fakeStorageFind(const char* key)
{
    for (size_t i = 0; i < sizeof(fakeStorage) / sizeof(fakeStorage[0]); ++i)
        if (fakeStorage[i].present && strcmp(fakeStorage[i].key, key) == 0)
            return static_cast<int>(i);
    return -1;
}

CommonAppStorageReadResult commonAppStorageReadResult(
    const char* key, void* destination, size_t capacity, size_t& actualLength)
{
    actualLength = 0;
    if (key == nullptr || destination == nullptr || capacity == 0)
        return CommonAppStorageReadResult::ERROR;
    const int index = fakeStorageFind(key);
    if (index < 0) return CommonAppStorageReadResult::NOT_FOUND;
    const FakeStorageEntry& entry = fakeStorage[static_cast<size_t>(index)];
    if (entry.length > capacity)
        return CommonAppStorageReadResult::BUFFER_TOO_SMALL;
    memcpy(destination, entry.bytes, entry.length);
    actualLength = entry.length;
    return CommonAppStorageReadResult::OK;
}

bool commonAppStorageWrite(const char* key, const void* source, size_t length)
{
    if (key == nullptr || source == nullptr || length == 0 ||
        length > FAKE_STORAGE_BLOB_CAPACITY ||
        (fakeStorageFailWriteKey != nullptr &&
         strcmp(key, fakeStorageFailWriteKey) == 0))
        return false;
    int index = fakeStorageFind(key);
    if (index < 0) {
        for (size_t i = 0; i < sizeof(fakeStorage) / sizeof(fakeStorage[0]); ++i) {
            if (!fakeStorage[i].present) {
                index = static_cast<int>(i);
                break;
            }
        }
    }
    if (index < 0) return false;
    FakeStorageEntry& entry = fakeStorage[static_cast<size_t>(index)];
    entry.key = key;
    memcpy(entry.bytes, source, length);
    entry.length = length;
    entry.present = true;
    return true;
}

bool commonAppStorageRemove(const char* key)
{
    const int index = key == nullptr ? -1 : fakeStorageFind(key);
    if (index < 0) return true;
    fakeStorage[static_cast<size_t>(index)].present = false;
    return true;
}

int main()
{
    ScaleApplicationConfig config = defaultScaleApplicationConfig();
    assert(validateScaleApplicationConfig(config));
    assert(config.profileId == ScaleProfileId::CAS_PRII);
    assert(config.baudRate == 9600);
    assert(config.framing == ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT);
    assert(config.dataBits == 8);
    assert(config.parity == ScaleParity::NONE);
    assert(config.stopBits == ScaleStopBits::ONE);
    assert(!config.flowControl);

    assert(parserForProfile(ScaleProfileId::CAS_PRII) == ParserId::PRII);
    assert(parserForProfile(ScaleProfileId::CAS_DBH) == ParserId::DBH);
    assert(parserForProfile(ScaleProfileId::CAS_DBIIE) == ParserId::DBIIE);
    assert(parserForProfile(ScaleProfileId::CAS_HDI) == ParserId::HDI);
    assert(parserForProfile(ScaleProfileId::CAS_SW) == ParserId::SW);

    config.profileId = ScaleProfileId::CAS_HDI;
    config.mode = ScaleTransmissionMode::UNKNOWN;
    config.framing = ScaleFraming::UNKNOWN;
    config.enabled = true;
    assert(!validateScaleApplicationConfig(config));
    config.enabled = false;
    assert(validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.mode = ScaleTransmissionMode::REQUEST;
    config.framing = ScaleFraming::PRII_REQUEST_15_BYTE;
    assert(validateScaleApplicationConfig(config));
    config.profileId = ScaleProfileId::CAS_DBH;
    assert(!validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.framing = ScaleFraming::CRLF_LINE;
    assert(validateScaleApplicationConfig(config));
    config.mode = ScaleTransmissionMode::CONTINUOUS;
    config.framing = ScaleFraming::CRLF_LINE;
    assert(!validateScaleApplicationConfig(config));

    ScaleProfileSet profiles = {};
    assert(makeDefaultScaleProfileSet(profiles));
    profiles.profiles[0].mode.value = ScaleTransmissionMode::CONTINUOUS;
    assert(!scaleProfileValid(profiles.profiles[0]));
    assert(!scaleProfileSetValid(profiles));

    // Choosing REQUEST must normalize its protocol dependencies automatically.
    // Simulate a stale/non-PR-II parser value arriving from the browser.
    assert(makeDefaultScaleProfileSet(profiles));
    const char requestUpdate[] = "1|CAS|PR-II|1|9600|8|0|1|0|2|1";
    assert(profileEditorUpdate(profiles, requestUpdate,
                               sizeof(requestUpdate) - 1));
    assert(profiles.profiles[0].mode.value == ScaleTransmissionMode::REQUEST);
    assert(profiles.profiles[0].parser == ParserId::PRII);
    assert(profiles.profiles[0].framing.value ==
           ScaleFraming::PRII_REQUEST_15_BYTE);
    assert(scaleProfileSetValid(profiles));

    // The former browser serialized ScaleStopBits::ONE as 0, while the
    // legacy full-update parser expected 1..2. Reproduce that rejection.
    assert(makeDefaultScaleProfileSet(profiles));
    const char oldBrowserPayload[] = "1|CAS|PR-II|0|9600|8|0|0|0|2|3";
    assert(!profileEditorUpdate(profiles, oldBrowserPayload,
                                sizeof(oldBrowserPayload) - 1));

    // The browser exposes only mode. All protocol dependencies are
    // resolved by APPLICATION and must survive a save/reload cycle.
    assert(makeDefaultScaleProfileSet(profiles));
    const char requestModeOnly[] = "1|2";
    assert(profileEditorSetMode(profiles, requestModeOnly,
                                sizeof(requestModeOnly) - 1));
    assert(profiles.profiles[0].mode.value == ScaleTransmissionMode::REQUEST);
    assert(profiles.profiles[0].parser == ParserId::PRII);
    assert(profiles.profiles[0].framing.value ==
           ScaleFraming::PRII_REQUEST_15_BYTE);
    assert(profiles.profiles[0].baud.value == 9600);
    assert(profiles.profiles[0].dataBits.value == 8);
    assert(profiles.profiles[0].parity.value == ScaleParity::NONE);
    assert(profiles.profiles[0].stopBits.value == ScaleStopBits::ONE);
    assert(!profiles.profiles[0].flowControl.value);
    assert(profileEditorSetMode(profiles, "1|1", 3));
    assert(profiles.profiles[0].mode.value == ScaleTransmissionMode::STABLE);
    assert(profiles.profiles[0].framing.value ==
           ScaleFraming::CRLF_THREE_LINES_MIDDLE_WEIGHT);
    assert(!profileEditorSetMode(profiles, "2|2", 3));
    assert(!profileEditorSetMode(profiles, "1|3", 3));
    assert(!profileEditorSetMode(profiles, "1|2|3", 5));
    assert(scaleProfileSetValid(profiles));
    assert(profileEditorSetMode(profiles, requestModeOnly,
                                sizeof(requestModeOnly) - 1));

    // Exercise the complete profile persistence contract through the CT
    // storage interface: update, inactive-bank write, readback, commit marker,
    // simulated reboot, and reload of all REQUEST dependencies.
    uint8_t storageScratch[SCALE_PROFILE_STORAGE_MAX] = {};
    uint32_t savedGeneration = 0;
    uint8_t savedBank = 0;
    assert(saveScaleProfileSet(profiles, storageScratch, sizeof(storageScratch),
                               0, 0, savedGeneration, savedBank));
    assert(savedGeneration == 1);
    assert(savedBank == 0);

    ScaleProfileSet restoredProfiles = {};
    uint32_t loadedGeneration = 0;
    uint8_t loadedBank = 0;
    assert(loadScaleProfileSet(restoredProfiles, storageScratch,
                               sizeof(storageScratch), loadedGeneration,
                               loadedBank) == ScaleProfileLoadResult::OK);
    assert(loadedGeneration == savedGeneration);
    assert(loadedBank == savedBank);
    assert(restoredProfiles.profiles[0].mode.value ==
           ScaleTransmissionMode::REQUEST);
    assert(restoredProfiles.profiles[0].parser == ParserId::PRII);
    assert(restoredProfiles.profiles[0].framing.value ==
           ScaleFraming::PRII_REQUEST_15_BYTE);

    // A failed active-bank marker write must not replace the previous commit.
    profiles.profiles[0].baud.value = 4800;
    fakeStorageFailWriteKey = "sp_active";
    uint32_t failedGeneration = savedGeneration;
    uint8_t failedBank = savedBank;
    ScaleProfileSaveStage failedStage = ScaleProfileSaveStage::NONE;
    assert(!saveScaleProfileSet(profiles, storageScratch,
                                sizeof(storageScratch), savedGeneration,
                                savedBank, failedGeneration, failedBank,
                                &failedStage));
    assert(failedStage == ScaleProfileSaveStage::ACTIVE_MARKER);
    assert(strcmp(scaleProfileSaveStageText(failedStage), "active-marker") == 0);
    assert(failedGeneration == savedGeneration);
    assert(failedBank == savedBank);
    fakeStorageFailWriteKey = nullptr;

    restoredProfiles = {};
    loadedGeneration = 0;
    loadedBank = 0;
    assert(loadScaleProfileSet(restoredProfiles, storageScratch,
                               sizeof(storageScratch), loadedGeneration,
                               loadedBank) == ScaleProfileLoadResult::OK);
    assert(restoredProfiles.profiles[0].baud.value == 9600);
    assert(restoredProfiles.profiles[0].mode.value ==
           ScaleTransmissionMode::REQUEST);
    assert(restoredProfiles.profiles[0].parser == ParserId::PRII);
    assert(restoredProfiles.profiles[0].framing.value ==
           ScaleFraming::PRII_REQUEST_15_BYTE);

    config = defaultScaleApplicationConfig();
    config.mode = ScaleTransmissionMode::REQUEST;
    config.framing = ScaleFraming::PRII_REQUEST_15_BYTE;
    assert(validateScaleApplicationConfig(config));
    config.profileId = ScaleProfileId::CAS_DBH;
    assert(!validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.baudRate = 0;
    assert(!validateScaleApplicationConfig(config));

    config = defaultScaleApplicationConfig();
    config.mode = static_cast<ScaleTransmissionMode>(255);
    assert(!validateScaleApplicationConfig(config));
    config = defaultScaleApplicationConfig();
    config.framing = static_cast<ScaleFraming>(255);
    assert(!validateScaleApplicationConfig(config));
    return 0;
}
