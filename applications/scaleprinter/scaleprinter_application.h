#pragma once

#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include "scale_stream_decoder.h"
#include "scale_application_config.h"
#include "scale_profile_repository.h"
#include "scale_prii_request.h"

namespace scaleprinter {

static const char APPLICATION_NAME[] = "ScalePrinter";
static const char APPLICATION_VERSION[] = "0.1.0-dev";

// Minimal APPLICATION-owned UART consumer. It does not know physical pins,
// Serial1, or the Arduino UART object.
static CommonUartHandle uartHandle = {0, 0};
static bool uartReady = false;
static volatile uint32_t receivedByteCount = 0;
static volatile uint8_t lastReceivedByte = 0;
static uint8_t recentBytes[16] = {};
static uint8_t recentByteWriteIndex = 0;
static uint8_t recentByteCount = 0;
static bool receiveFaultReported = false;
static ScaleStreamDecoder streamDecoder;
static ScalePRIIRequest priiRequest;
static bool requestResultPublished = false;

// Bounded REQUEST-only protocol trace. The ring stores ASCII records and never
// allocates heap memory; STABLE receive processing does not write to it.
static char priiRequestDiagnostic[384] = {};
static uint16_t priiRequestDiagnosticWrite = 0;
static uint16_t priiRequestDiagnosticCount = 0;

inline void appendPRIIRequestDiagnostic(const char* format, ...)
{
    if (format == nullptr) return;
    char line[64];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (length <= 0) return;
    const size_t count = static_cast<size_t>(length) < sizeof(line)
        ? static_cast<size_t>(length) : sizeof(line) - 1;
    for (size_t i = 0; i < count; ++i) {
        priiRequestDiagnostic[priiRequestDiagnosticWrite] = line[i];
        priiRequestDiagnosticWrite = static_cast<uint16_t>(
            (priiRequestDiagnosticWrite + 1) % sizeof(priiRequestDiagnostic));
        if (priiRequestDiagnosticCount < sizeof(priiRequestDiagnostic))
            ++priiRequestDiagnosticCount;
    }
    const char newline = '\n';
    priiRequestDiagnostic[priiRequestDiagnosticWrite] = newline;
    priiRequestDiagnosticWrite = static_cast<uint16_t>(
        (priiRequestDiagnosticWrite + 1) % sizeof(priiRequestDiagnostic));
    if (priiRequestDiagnosticCount < sizeof(priiRequestDiagnostic))
        ++priiRequestDiagnosticCount;
}

inline size_t copyPRIIRequestDiagnostic(char* output, size_t capacity)
{
    if (output == nullptr || capacity == 0) return 0;
    const size_t count = priiRequestDiagnosticCount < capacity - 1
        ? priiRequestDiagnosticCount : capacity - 1;
    const size_t oldest = (priiRequestDiagnosticWrite +
        sizeof(priiRequestDiagnostic) - priiRequestDiagnosticCount) %
        sizeof(priiRequestDiagnostic);
    for (size_t i = 0; i < count; ++i)
        output[i] = priiRequestDiagnostic[(oldest + i) % sizeof(priiRequestDiagnostic)];
    output[count] = '\0';
    return count;
}

inline const char* priiRequestStateName(ScaleRequestState state)
{
    switch (state) {
        case ScaleRequestState::WAIT_ACK: return "WAIT_ACK";
        case ScaleRequestState::SEND_REQUEST: return "SEND_REQUEST";
        case ScaleRequestState::WAIT_FRAME: return "WAIT_FRAME";
        case ScaleRequestState::COMPLETE: return "COMPLETE";
        case ScaleRequestState::TIMEOUT: return "TIMEOUT";
        case ScaleRequestState::ERROR: return "ERROR";
        default: return "IDLE";
    }
}
static ScaleApplicationConfig applicationConfig = defaultScaleApplicationConfig();
static ScaleProfileSet applicationProfiles = {};
static uint32_t profileStorageGeneration = 0;
static uint8_t profileStorageActiveBank = 0;
// Reuse one bounded buffer for sequential profile load/save operations.
// Keeping the serialization scratch off the 4 KB APPLICATION worker stack
// reduces peak stack pressure on Classic ESP32.
static uint8_t profileStorageScratch[SCALE_PROFILE_STORAGE_MAX] = {};
static bool profileSetLoaded = false;

inline bool loadProfiles()
{
    uint32_t generation = 0;
    uint8_t activeBank = 0;
    const ScaleProfileLoadResult result = loadScaleProfileSet(
        applicationProfiles, profileStorageScratch, sizeof(profileStorageScratch),
        generation, activeBank);
    if (result == ScaleProfileLoadResult::OK) {
        profileStorageGeneration = generation;
        profileStorageActiveBank = activeBank;
        profileSetLoaded = true;
        return true;
    }

    if (!makeDefaultScaleProfileSet(applicationProfiles)) {
        profileSetLoaded = false;
        return false;
    }
    profileStorageGeneration = 0;
    profileStorageActiveBank = 0;
    // Only a genuinely empty store is a first-boot state. On I/O failure or
    // corrupt data, defaults may be used in RAM but must never overwrite NVS.
    profileSetLoaded = result == ScaleProfileLoadResult::NOT_FOUND;
    return profileSetLoaded;
}

inline bool saveProfiles()
{
    if (!profileSetLoaded) loadProfiles();
    if (!profileSetLoaded) return false;
    uint32_t savedGeneration = profileStorageGeneration;
    uint8_t savedBank = profileStorageActiveBank;
    ScaleProfileSaveStage failedStage = ScaleProfileSaveStage::NONE;
    if (!saveScaleProfileSet(applicationProfiles, profileStorageScratch,
                             sizeof(profileStorageScratch), profileStorageGeneration,
                             profileStorageActiveBank,
                             savedGeneration, savedBank, &failedStage)) {
        Serial.printf("ScalePrinter PROFILE_SAVE_FAILED stage=%s board=%s\\n",
            scaleProfileSaveStageText(failedStage),
#if defined(CONFIG_IDF_TARGET_ESP32)
            "classic-esp32"
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
            "esp32-c3"
#else
            "unknown"
#endif
        );
        return false;
    }
    profileStorageGeneration = savedGeneration;
    profileStorageActiveBank = savedBank;
    return true;
}

inline bool clearProfileStorage()
{
    // Resolve the committed bank from NVS at reset time. The cached value may
    // be unavailable/defaulted when boot-time profile loading failed, and must
    // not be used to decide which bank is safe to remove first.
    uint8_t marker = 0;
    size_t markerLength = 0;
    const CommonAppStorageReadResult markerResult = commonAppStorageReadResult(
        SCALE_PROFILE_ACTIVE_KEY, &marker, sizeof(marker), markerLength);
    if (markerResult == CommonAppStorageReadResult::ERROR ||
        markerResult == CommonAppStorageReadResult::BUFFER_TOO_SMALL)
        return false;

    if (markerResult != CommonAppStorageReadResult::OK ||
        markerLength != sizeof(marker) || marker > 1) {
        // Without a valid marker, the surviving bank may be the recovery bank
        // after an interrupted reset. Never guess which bank is safe to delete.
        uint8_t probe = 0;
        size_t probeLength = 0;
        const CommonAppStorageReadResult bankAResult = commonAppStorageReadResult(
            SCALE_PROFILE_BANK_A_KEY, &probe, sizeof(probe), probeLength);
        if (bankAResult == CommonAppStorageReadResult::ERROR ||
            bankAResult == CommonAppStorageReadResult::BUFFER_TOO_SMALL)
            return false;
        const CommonAppStorageReadResult bankBResult = commonAppStorageReadResult(
            SCALE_PROFILE_BANK_B_KEY, &probe, sizeof(probe), probeLength);
        if (bankBResult == CommonAppStorageReadResult::ERROR ||
            bankBResult == CommonAppStorageReadResult::BUFFER_TOO_SMALL)
            return false;
        // Both banks absent means there is nothing left to clear. If either
        // bank exists, leave it untouched for loader recovery or factory reset.
        return bankAResult == CommonAppStorageReadResult::NOT_FOUND &&
               bankBResult == CommonAppStorageReadResult::NOT_FOUND;
    }

    uint8_t activeBank = marker;
    uint8_t scratch[SCALE_PROFILE_STORAGE_MAX] = {};
    for (uint8_t attempt = 0; attempt < 2; ++attempt) {
        const uint8_t candidateBank = attempt == 0
            ? marker : static_cast<uint8_t>(marker ^ 1);
        size_t candidateLength = 0;
        const CommonAppStorageReadResult bankResult = commonAppStorageReadResult(
            scaleProfileBankKey(candidateBank), scratch, sizeof(scratch),
            candidateLength);
        if (bankResult == CommonAppStorageReadResult::ERROR ||
            bankResult == CommonAppStorageReadResult::BUFFER_TOO_SMALL)
            return false;
        if (bankResult != CommonAppStorageReadResult::OK) continue;

        uint32_t candidateGeneration = 0;
        uint8_t candidateCount = 0;
        uint16_t candidateSelectedId = 0;
        if (validateScaleProfileSetPayload(scratch, candidateLength,
                candidateGeneration, candidateCount, candidateSelectedId)) {
            activeBank = candidateBank;
            break;
        }
    }
    // If neither bank contains a valid catalog, no profile data is recoverable;
    // retain the marker's bank as the deterministic deletion order.
    const uint8_t inactiveBank = static_cast<uint8_t>(activeBank ^ 1);

    // Keep the commit marker valid until the inactive bank is removed.
    // Then remove the marker and finally the active bank. If the last removal
    // fails, the sole remaining bank is still discoverable by the loader.
    if (!commonAppStorageRemove(scaleProfileBankKey(inactiveBank)))
        return false;
    if (!commonAppStorageRemove(SCALE_PROFILE_ACTIVE_KEY))
        return false;
    if (!commonAppStorageRemove(scaleProfileBankKey(activeBank)))
        return false;

    // The reset handler schedules a reboot after this callback succeeds.
    // Do not mutate worker-owned RAM state from the COMMON HTTP context.
    return true;
}

inline const ScaleProfileSet& getApplicationProfiles()
{
    return applicationProfiles;
}

inline const ScaleProfile* getSelectedScaleProfile()
{
    const int8_t index = findScaleProfileIndex(
        applicationProfiles, applicationProfiles.selectedId);
    return index < 0 ? nullptr : &applicationProfiles.profiles[index];
}
static ScaleWeightResult latestWeight = {};
static uint32_t decodedWeightCount = 0;
static uint32_t invalidFrameCount = 0;
static uint32_t lineOverflowCount = 0;

static const int ERROR_UART_ACQUIRE = 2001;
static const int ERROR_UART_HANDLE = 2002;
static const int ERROR_SCALE_PROFILE_UNAVAILABLE = 2003;
static const int ERROR_UART_RELEASE = 2004;
static const int ERROR_UPLOAD_RECOVERY = 2005;

inline ParserId parserForSelectedProfile()
{
    // applySelectedProfileConfig() has already resolved the selected profile.
    // Reuse that compact runtime value instead of scanning the profile array
    // for every received byte.
    return parserForProfile(applicationConfig.profileId);
}

inline bool applySelectedProfileConfig()
{
    // The physical UART parameters are fixed at acquisition time. Never
    // replace the active parser/framing config while COMMON still owns a UART
    // opened with the previous profile. Stop first, then apply and reacquire.
    if (uartReady) return false;

    // Fail closed before inspecting storage or the selected profile. A failed
    // reload must never leave an earlier/default runtime config marked active.
    applicationConfig.enabled = false;

    // Do not activate a fallback profile when persisted data was unreadable
    // or corrupt. Defaults are usable only on a genuinely empty first boot.
    if (!profileSetLoaded) return false;

    const ScaleProfile* profile = getSelectedScaleProfile();
    if (profile == nullptr || !scaleProfileValid(*profile)) return false;

    applicationConfig.version = 1;
    switch (profile->parser) {
        case ParserId::PRII: applicationConfig.profileId = ScaleProfileId::CAS_PRII; break;
        case ParserId::DBH: applicationConfig.profileId = ScaleProfileId::CAS_DBH; break;
        case ParserId::DBIIE: applicationConfig.profileId = ScaleProfileId::CAS_DBIIE; break;
        case ParserId::HDI: applicationConfig.profileId = ScaleProfileId::CAS_HDI; break;
        case ParserId::SW: applicationConfig.profileId = ScaleProfileId::CAS_SW; break;
        default: return false;
    }

    const bool serialKnown = profile->baud.defined && profile->dataBits.defined &&
        profile->parity.defined && profile->stopBits.defined &&
        profile->flowControl.defined;
    const CommonConnectionSettings* connectionSettings = commonGetConnectionSettings();
    const bool serialSupported = serialKnown && connectionSettings != nullptr &&
        profile->baud.value == connectionSettings->uartBaud &&
        profile->dataBits.value == 8 &&
        profile->parity.value == ScaleParity::NONE &&
        profile->stopBits.value == ScaleStopBits::ONE &&
        !profile->flowControl.value;

    applicationConfig.baudRate = profile->baud.value;
    applicationConfig.dataBits = profile->dataBits.value;
    applicationConfig.parity = profile->parity.value;
    applicationConfig.stopBits = profile->stopBits.value;
    applicationConfig.flowControl = profile->flowControl.value;
    applicationConfig.mode = profile->mode.defined
        ? profile->mode.value : ScaleTransmissionMode::UNKNOWN;
    applicationConfig.framing = profile->framing.defined
        ? profile->framing.value : ScaleFraming::UNKNOWN;
    const bool modeSupported =
        applicationConfig.mode == ScaleTransmissionMode::STABLE ||
        (applicationConfig.mode == ScaleTransmissionMode::REQUEST &&
         applicationConfig.profileId == ScaleProfileId::CAS_PRII &&
         applicationConfig.framing == ScaleFraming::PRII_REQUEST_15_BYTE);
    const bool configSupported = serialSupported && modeSupported &&
        applicationConfig.framing != ScaleFraming::UNKNOWN;
    applicationConfig.enabled = false;
    if (!configSupported || !validateScaleApplicationConfig(applicationConfig))
        return false;

    applicationConfig.enabled = true;
    return true;
}

inline bool startUart()
{
    if (uartReady) {
        int available = 0;
        if (commonUartAvailable(uartHandle, available)) return true;
        // The handle became stale outside the APPLICATION's ownership.
        // Drop only the local stale handle, then attempt a fresh acquisition.
        uartReady = false;
        uartHandle = {0, 0};
    }

    if (!applicationConfig.enabled ||
        !validateScaleApplicationConfig(applicationConfig) ||
        commonGetConnectionSettings() == nullptr ||
        applicationConfig.baudRate != commonGetConnectionSettings()->uartBaud) {
        return false;
    }

    if (!commonUartAcquire(CommonUartPort::UART1, uartHandle)) {
        return false;
    }

    uartReady = true;
    receivedByteCount = 0;
    lastReceivedByte = 0;
    recentByteWriteIndex = 0;
    recentByteCount = 0;
    receiveFaultReported = false;
    streamDecoder.reset();
    priiRequest.reset();
    requestResultPublished = false;
    latestWeight.weightKg = 0.0f;
    latestWeight.status = '?';
    latestWeight.stable = false;
    decodedWeightCount = 0;
    invalidFrameCount = 0;
    lineOverflowCount = 0;
    return true;
}

// Bounded work per appLoop() invocation preserves the COMMON heartbeat.
inline bool receiveAvailableBytes()
{
    if (!uartReady) return false;

    int available = 0;
    if (!commonUartAvailable(uartHandle, available)) return false;

    // Bound each pass; remaining bytes are consumed by the next appLoop().
    uint8_t budget = 64;
    while (available > 0 && budget > 0) {
        const int value = commonUartRead(uartHandle);
        if (value < 0) return false;
        const uint8_t received = static_cast<uint8_t>(value);
        lastReceivedByte = received;
        recentBytes[recentByteWriteIndex] = received;
        recentByteWriteIndex = static_cast<uint8_t>((recentByteWriteIndex + 1) & 0x0F);
        if (recentByteCount < sizeof(recentBytes)) ++recentByteCount;
        ++receivedByteCount;
        const ScaleDecodeEvent event = streamDecoder.feed(
            received, parserForSelectedProfile(),
            applicationConfig.mode, applicationConfig.framing, latestWeight);
        if (event == ScaleDecodeEvent::WEIGHT) ++decodedWeightCount;
        if (event == ScaleDecodeEvent::INVALID_FRAME) ++invalidFrameCount;
        if (event == ScaleDecodeEvent::LINE_OVERFLOW) ++lineOverflowCount;
        --budget;
        --available;
    }
    return true;
}

inline bool startPRIIRequest(uint32_t now)
{
    if (!uartReady || applicationConfig.mode != ScaleTransmissionMode::REQUEST ||
        applicationConfig.profileId != ScaleProfileId::CAS_PRII ||
        applicationConfig.framing != ScaleFraming::PRII_REQUEST_15_BYTE)
        return false;

    // Each manual click starts a fresh one-shot exchange instead of waiting
    // for a previous unanswered request to reach its worker deadline.
    if (priiRequest.busy() || priiRequest.state() == ScaleRequestState::TIMEOUT ||
        priiRequest.state() == ScaleRequestState::ERROR ||
        priiRequest.state() == ScaleRequestState::COMPLETE)
        priiRequest.reset();
    requestResultPublished = false;
    int available = 0;
    if (!commonUartAvailable(uartHandle, available)) {
        appendPRIIRequestDiagnostic("ERROR UART_AVAILABLE_START");
        return false;
    }
    const bool staleBacklog = available > 64;
    int drainBudget = staleBacklog ? 64 : available;
    while (drainBudget-- > 0) {
        if (commonUartRead(uartHandle) < 0) {
            appendPRIIRequestDiagnostic("ERROR UART_DRAIN");
            return false;
        }
    }
    if (staleBacklog) {
        appendPRIIRequestDiagnostic("ERROR RX_BACKLOG bytes=%d", available);
        return false;
    }
    appendPRIIRequestDiagnostic("START t=%lu", static_cast<unsigned long>(now));
    const uint8_t command = SCALE_PRII_REQUEST_START_COMMAND;
    const int written = commonUartWrite(uartHandle, &command, 1);
    appendPRIIRequestDiagnostic("TX 05 n=%d", written);
    if (written != 1) {
        appendPRIIRequestDiagnostic("ERROR TX_START");
        return false;
    }
    if (!priiRequest.begin(now)) {
        appendPRIIRequestDiagnostic("ERROR BEGIN");
        return false;
    }
    appendPRIIRequestDiagnostic("STATE WAIT_ACK");
    requestResultPublished = false;
    return true;
}

inline bool servicePRIIRequest(uint32_t now)
{
    if (!uartReady) return false;
    if (!priiRequest.busy()) return true;
    if (priiRequest.state() == ScaleRequestState::SEND_REQUEST) {
        const uint8_t command = SCALE_PRII_REQUEST_WEIGHT_COMMAND;
        const int written = commonUartWrite(uartHandle, &command, 1);
        appendPRIIRequestDiagnostic("TX 11 n=%d", written);
        if (written != 1) {
            appendPRIIRequestDiagnostic("ERROR TX_WEIGHT");
            priiRequest.fail();
            return false;
        }
        priiRequest.markRequestSent(now);
        appendPRIIRequestDiagnostic("STATE WAIT_FRAME");
    }
    int available = 0;
    if (!commonUartAvailable(uartHandle, available)) {
        appendPRIIRequestDiagnostic("ERROR UART_AVAILABLE_RX");
        return false;
    }
    uint8_t budget = 64;
    while (available > 0 && budget > 0) {
        const int value = commonUartRead(uartHandle);
        if (value < 0) {
            appendPRIIRequestDiagnostic("ERROR UART_READ");
            return false;
        }
        const uint8_t received = static_cast<uint8_t>(value);
        appendPRIIRequestDiagnostic("RX %02X", static_cast<unsigned>(received));
        lastReceivedByte = received;
        recentBytes[recentByteWriteIndex] = received;
        recentByteWriteIndex = static_cast<uint8_t>((recentByteWriteIndex + 1) & 0x0F);
        if (recentByteCount < sizeof(recentBytes)) ++recentByteCount;
        ++receivedByteCount;
        const ScaleRequestState stateBefore = priiRequest.state();
        if (priiRequest.feed(received, now, latestWeight) && !requestResultPublished) {
            ++decodedWeightCount;
            requestResultPublished = true;
            appendPRIIRequestDiagnostic("FRAME OK weight=%.4f",
                static_cast<double>(latestWeight.weightKg));
        }
        if (stateBefore == ScaleRequestState::WAIT_ACK &&
            priiRequest.state() == ScaleRequestState::SEND_REQUEST)
            appendPRIIRequestDiagnostic("ACK 06");
        if (stateBefore != priiRequest.state()) {
            appendPRIIRequestDiagnostic("STATE %s",
                priiRequestStateName(priiRequest.state()));
        }
        if (stateBefore != ScaleRequestState::ERROR &&
            priiRequest.state() == ScaleRequestState::ERROR) {
            ++invalidFrameCount;
            appendPRIIRequestDiagnostic("FRAME ERROR");
        }
        --budget; --available;
    }
    const ScaleRequestState beforeTick = priiRequest.state();
    priiRequest.tick(now);
    if (beforeTick != priiRequest.state()) {
        if (priiRequest.state() == ScaleRequestState::TIMEOUT)
            appendPRIIRequestDiagnostic("TIMEOUT phase=%u",
                static_cast<unsigned>(priiRequest.timeoutPhase()));
        else
            appendPRIIRequestDiagnostic("STATE %s",
                priiRequestStateName(priiRequest.state()));
    }
    return true;
}

inline ScaleRequestState getPRIIRequestState() { return priiRequest.state(); }

inline bool stopUart()
{
    priiRequest.reset();
    requestResultPublished = false;
    if (!uartReady) return true;
    if (commonUartRelease(uartHandle)) {
        uartReady = false;
        return true;
    }

    // COMMON rejected the handle: it is no longer valid for this owner.
    // Do not retain a stale handle or claim that UART is still allocated.
    uartReady = false;
    uartHandle = {0, 0};
    return false;
}

// Called at the beginning of a new APPLICATION setup. The previous worker may
// have exited unexpectedly without appStop(); discard its UART ownership before
// applying a profile. A failed release invalidates only the local handle;
// startUart() remains the authority on whether COMMON can grant the resource.
inline void prepareUartForApplicationSetup()
{
    if (uartReady) (void)stopUart();
}

inline const ScaleApplicationConfig& getApplicationConfig()
{
    return applicationConfig;
}

inline bool setApplicationConfig(const ScaleApplicationConfig& config)
{
    if (uartReady || !validateScaleApplicationConfig(config)) return false;
    applicationConfig = config;
    streamDecoder.reset();
    latestWeight.weightKg = 0.0f;
    latestWeight.status = '?';
    latestWeight.stable = false;
    decodedWeightCount = 0;
    invalidFrameCount = 0;
    lineOverflowCount = 0;
    return true;
}

inline bool isUartReady() { return uartReady; }
inline float getLatestWeightKg() { return latestWeight.weightKg; }
inline bool hasStableWeight() { return latestWeight.stable; }
inline char getWeightStatus() { return latestWeight.status; }
inline uint32_t getDecodedWeightCount() { return decodedWeightCount; }
inline uint32_t getInvalidFrameCount() { return invalidFrameCount; }
inline uint32_t getLineOverflowCount() { return lineOverflowCount; }
inline uint32_t getReceivedByteCount() { return receivedByteCount; }
inline uint8_t getLastReceivedByte() { return lastReceivedByte; }
inline uint8_t getRecentByteCount() { return recentByteCount; }
inline size_t getPRIIRequestDiagnostic(char* output, size_t capacity) { return copyPRIIRequestDiagnostic(output, capacity); }
inline uint8_t getRecentByte(uint8_t index)
{
    if (index >= recentByteCount) return 0;
    const uint8_t oldest = static_cast<uint8_t>((recentByteWriteIndex + sizeof(recentBytes) - recentByteCount) & 0x0F);
    return recentBytes[(oldest + index) & 0x0F];
}

} // namespace scaleprinter
