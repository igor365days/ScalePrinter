#pragma once

#include <string.h>
#include <strings.h>

#include "scaleprinter_application.h"
#include "scale_profile_editor.h"
#include "scaleprinter_printer_transport.h"
#include "scaleprinter_print_command.h"
#include "scaleprinter_legacy_selection.h"
#include "scaleprinter_catalog_repository.h"
#include "scaleprinter_upload_recovery.h"
#include "scaleprinter_product_import_json.h"

// ScalePrinter APPLICATION binding. All hardware access goes through
// COMMON's logical UART API; this file is excluded from standalone CT builds.

inline void appLoadConfig()
{
    // Preserve the legacy ScalePrinter startup order: initialize LittleFS
    // before COMMON starts Wi-Fi and exposes the catalog upload page.
    if (!commonAppFileInitialize()) {
        Serial.println("ScalePrinter: LittleFS initialization failed.");
        return;
    }
    scaleprinter::loadProfiles();
}

inline void appSaveConfig()
{
    if (!scaleprinter::saveProfiles())
        Serial.println("ScalePrinter: profile catalog save failed.");
}

inline bool appResetConfig()
{
    return scaleprinter::clearProfileStorage();
}

inline bool appFactoryReset()
{
    // COMMON has already cleared the complete APPLICATION NVS namespace.
    // The reset handler schedules a reboot; do not mutate worker-owned RAM
    // from the HTTP context or repeat NVS removals.
    return true;
}

inline bool acceptUploadedProduct(const scaleprinter::ProductRecord&, void*) { return true; }
inline bool acceptUploadedTemplate(const scaleprinter::TemplateRecord&, void*) { return true; }

static uint32_t scalePrinterHandledWeightCount = 0;
static scaleprinter::PrintDiagnostic scalePrinterLastPrintDiagnostic =
    scaleprinter::PrintDiagnostic::NONE;
static char scalePrinterLastTemplatePath[80] = {};

enum class ScalePrinterUploadContext : uint8_t {
    PRODUCTS = 1,
    TEMPLATES = 2
};

// Weight telemetry is application-owned. Keep the worker-to-HTTP snapshot
// synchronized without exposing scale semantics or mutable state through CT.
struct ScalePrinterWeightSnapshot {
    float weightKg;
    bool hasWeight;
    bool stable;
    bool uartReady;
    bool requestMode;
    uint8_t requestState;
    uint8_t requestTimeoutPhase;
    uint32_t receivedBytes;
    uint8_t lastByte;
    char requestDiagnostic[384];
};
static portMUX_TYPE scalePrinterWeightSnapshotMux = portMUX_INITIALIZER_UNLOCKED;
static ScalePrinterWeightSnapshot scalePrinterWeightSnapshot = {};

// Shared by the synchronous HTTP callbacks (WebServer dispatch is single-threaded).
// Keep the bounded copy off the Arduino loop stack.
static uint8_t scalePrinterWebActionResponse[COMMON_APP_WEB_ACTION_RESPONSE_CAPACITY] = {};

inline void scalePrinterPublishWeightSnapshot()
{
    portENTER_CRITICAL(&scalePrinterWeightSnapshotMux);
    scalePrinterWeightSnapshot.weightKg = scaleprinter::getLatestWeightKg();
    scalePrinterWeightSnapshot.hasWeight = scaleprinter::getDecodedWeightCount() != 0;
    scalePrinterWeightSnapshot.stable = scaleprinter::hasStableWeight();
    scalePrinterWeightSnapshot.uartReady = scaleprinter::isUartReady();
    scalePrinterWeightSnapshot.requestMode = scaleprinter::getApplicationConfig().mode ==
        scaleprinter::ScaleTransmissionMode::REQUEST;
    scalePrinterWeightSnapshot.requestState =
        static_cast<uint8_t>(scaleprinter::getPRIIRequestState());
    scalePrinterWeightSnapshot.requestTimeoutPhase =
        static_cast<uint8_t>(scaleprinter::priiRequest.timeoutPhase());
    scalePrinterWeightSnapshot.receivedBytes = scaleprinter::getReceivedByteCount();
    scalePrinterWeightSnapshot.lastByte = scaleprinter::getLastReceivedByte();
    scaleprinter::getPRIIRequestDiagnostic(
        scalePrinterWeightSnapshot.requestDiagnostic,
        sizeof(scalePrinterWeightSnapshot.requestDiagnostic));
    portEXIT_CRITICAL(&scalePrinterWeightSnapshotMux);
}

inline ScalePrinterWeightSnapshot scalePrinterReadWeightSnapshot()
{
    portENTER_CRITICAL(&scalePrinterWeightSnapshotMux);
    const ScalePrinterWeightSnapshot snapshot = scalePrinterWeightSnapshot;
    portEXIT_CRITICAL(&scalePrinterWeightSnapshotMux);
    return snapshot;
}

// One print path for automatic stable readings and manual weight entry.
inline bool appPrintWeightText(const char* weight)
{
    const scaleprinter::ProductRecord* product =
        scaleprinter::getSelectedProductRecord();
    const scaleprinter::TemplateRecord* label =
        scaleprinter::getSelectedTemplateRecord();
    scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::NONE;
    scalePrinterLastTemplatePath[0] = '\0';
    if (product == nullptr || label == nullptr || weight == nullptr) {
        scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::INVALID_ARGUMENT;
        Serial.println("ScalePrinter PRINT: нет выбранного товара/шаблона или веса");
        return false;
    }
    char templatePath[80];
    const int pathLength = snprintf(templatePath, sizeof(templatePath),
                                    "/templates/%s", label->file);
    if (pathLength <= 0 || static_cast<size_t>(pathLength) >= sizeof(templatePath)) {
        scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::INVALID_ARGUMENT;
        Serial.println("ScalePrinter PRINT: путь шаблона превышает буфер");
        return false;
    }
    memcpy(scalePrinterLastTemplatePath, templatePath, static_cast<size_t>(pathLength) + 1);
    static char command[scaleprinter::PRINT_COMMAND_CAPACITY];
    static char barcode[14];
    size_t commandLength = 0;
    const scaleprinter::PrintCommandInput input = {
        product->name, weight, product->composition, product->pricePerKg,
        product->productCode, "Вага:", "кг.", "Склад:", "Ціна:",
        "Сума:", "грн."
    };
    if (!scaleprinter::buildPrintCommand(input, command, sizeof(command),
                                         commandLength, barcode)) {
        scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::COMMAND_BUILD_FAILED;
        Serial.println("ScalePrinter PREPARE: buildPrintCommand отклонил данные товара/веса или размер команды");
        return false;
    }
    const CommonConnectionSettings* connectionSettings = commonGetConnectionSettings();
    if (connectionSettings == nullptr) {
        scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::INVALID_ARGUMENT;
        Serial.println("ScalePrinter PRINT: COMMON не вернул настройки подключения");
        return false;
    }
    const bool sent = scaleprinter::sendStoredLabelFile(
        connectionSettings->printerAddress, connectionSettings->printerPort,
        templatePath, reinterpret_cast<const uint8_t*>(command), commandLength,
        scalePrinterLastPrintDiagnostic);
    if (scalePrinterLastPrintDiagnostic == scaleprinter::PrintDiagnostic::FILE_NOT_FOUND ||
        scalePrinterLastPrintDiagnostic == scaleprinter::PrintDiagnostic::FILE_OPEN_FAILED)
        Serial.printf("ScalePrinter template path: %s\\n", templatePath);
    Serial.printf("ScalePrinter PRINT: %s (code=%u, bytes=%u, printer=%u.%u.%u.%u:%u)\\n",
        scaleprinter::printDiagnosticText(scalePrinterLastPrintDiagnostic),
        static_cast<unsigned>(scalePrinterLastPrintDiagnostic),
        static_cast<unsigned>(commandLength),
        connectionSettings->printerAddress[0], connectionSettings->printerAddress[1],
        connectionSettings->printerAddress[2], connectionSettings->printerAddress[3],
        connectionSettings->printerPort);
    return sent;
}

inline bool appPrintCurrentStableWeight()
{
    if (!scaleprinter::hasStableWeight() ||
        scaleprinter::getLatestWeightKg() <= 0.0f)
        return false;
    char weight[16];
    const int count = snprintf(weight, sizeof(weight), "%.3f",
        static_cast<double>(scaleprinter::getLatestWeightKg()));
    return count > 0 && static_cast<size_t>(count) < sizeof(weight) &&
           appPrintWeightText(weight);
}

inline bool appPrintManualWeight(const char* payload, size_t payloadLength)
{
    scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::NONE;
    if (payload == nullptr || payloadLength == 0 || payloadLength >= 10) {
        scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::INVALID_ARGUMENT;
        return false;
    }
    char input[10];
    memcpy(input, payload, payloadLength);
    input[payloadLength] = '\0';
    uint32_t tenThousandthsKg = 0;
    if (!scaleprinter::parsePrintWeight(input, tenThousandthsKg)) {
        scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::INVALID_ARGUMENT;
        return false;
    }
    // Keep the user's entered decimal precision; the print-command builder
    // normalizes comma to dot and validates the numeric range.
    return appPrintWeightText(input);
}

// The APPLICATION repository owns backup/rollback semantics for catalog imports.
inline bool appCommitCatalogImport(const char* temporaryPath,
                                   const char* targetPath,
                                   const char* backupPath)
{
    bool rollbackFailed = false;
    bool backupCleanupFailed = false;
    const bool committed = scaleprinter::commitCatalogImport(
        temporaryPath, targetPath, backupPath,
        rollbackFailed, backupCleanupFailed);
    if (rollbackFailed)
        Serial.println("ScalePrinter: catalog rollback failed; backup retained.");
    if (backupCleanupFailed)
        Serial.println("ScalePrinter: catalog installed; stale backup could not be removed.");
    return committed;
}

// Multipart catalog upload is consumed only by the APPLICATION worker.
// A single temp file is written and validated before atomic replacement.
inline bool appHandleFileUpload(const CommonAppFileUploadRequest& request, uint8_t& errorCode)
{
    errorCode = 0;
    static bool active = false;
    static bool products = false;
    static bool catalogUpload = false;
    static char assetTargetPath[80] = {};
    static size_t expectedBytes = 0;
    static size_t writtenBytes = 0;
    static bool expectedSizeKnown = false;
    static const char* temporaryPath = nullptr;
    static const char* targetPath = nullptr;
    static const char* backupPath = nullptr;

    const auto clearActiveUpload = [&]() -> bool {
        if (!commonAppFileClose()) return false;
        if (temporaryPath != nullptr && !commonAppFileRemove(temporaryPath))
            return false;
        active = false;
        expectedBytes = writtenBytes = 0;
        expectedSizeKnown = false;
        return true;
    };

    if (!commonAppFileUploadRequestValid(request)) {
        errorCode = 1;
        return false;
    }

    if (request.event == CommonAppFileUploadEvent::START)
    {
        if (active) {
            if (!clearActiveUpload()) {
                errorCode = 6;
                return false;
            }
        } else if (temporaryPath != nullptr &&
                   !commonAppFileRemove(temporaryPath)) {
            // A prior abort may have failed after clearing the active flag.
            // Do not switch upload contexts until its old temp path is gone.
            errorCode = 6;
            return false;
        }
        const char* extension = strrchr(request.filename, '.');
        const bool jsonFile =
            extension != nullptr && strcasecmp(extension, ".json") == 0;
        if (request.context == static_cast<uint8_t>(ScalePrinterUploadContext::PRODUCTS)) {
            if (!jsonFile) {
                errorCode = 2;
                return false;
            }
            catalogUpload = true;
            products = true;
            temporaryPath = "/products.tmp";
            targetPath = "/products.json";
            backupPath = "/products.bak";
        } else if (request.context == static_cast<uint8_t>(ScalePrinterUploadContext::TEMPLATES) && jsonFile) {
            catalogUpload = true;
            products = false;
            temporaryPath = "/templates.tmp";
            targetPath = "/templates.json";
            backupPath = "/templates.bak";
        } else if (request.context == static_cast<uint8_t>(ScalePrinterUploadContext::TEMPLATES)) {
            const bool supportedAsset =
                extension != nullptr &&
                (strcasecmp(extension, ".zpl") == 0 ||
                 strcasecmp(extension, ".png") == 0 ||
                 strcasecmp(extension, ".jpg") == 0 ||
                 strcasecmp(extension, ".jpeg") == 0 ||
                 strcasecmp(extension, ".svg") == 0);
            if (!supportedAsset) {
                errorCode = 3;
                return false;
            }
            if (!commonAppFileMakeDirectory("/templates")) {
                errorCode = 4;
                return false;
            }
            char canonicalFilename[64];
            if (!scaleprinter::catalogCanonicalAssetName(
                    request.filename, canonicalFilename, sizeof(canonicalFilename)) ||
                !scaleprinter::catalogAssetNameValid(
                    canonicalFilename, strcasecmp(extension, ".zpl") != 0)) {
                errorCode = 3;
                return false;
            }
            const size_t filenameLength = strlen(canonicalFilename);
            if (filenameLength + 12 > sizeof(assetTargetPath)) {
                errorCode = 3;
                return false;
            }
            catalogUpload = false;
            products = false;
            temporaryPath = "/upload.tmp";
            memcpy(assetTargetPath, "/templates/", 11);
            memcpy(assetTargetPath + 11, canonicalFilename, filenameLength + 1);
            targetPath = assetTargetPath;
            backupPath = nullptr;
        } else {
            errorCode = 3;
            return false;
        }
        if ((products && !scaleprinter::recoverProductCatalogBackup()) ||
            (catalogUpload && !products &&
             !scaleprinter::recoverTemplateCatalogBackup())) {
            errorCode = 6;
            return false;
        }
        // Enforce the product catalog limit before creating the temporary file.
        const size_t uploadLimit = products
            ? scaleprinter::PRODUCT_CATALOG_IMPORT_MAX_BYTES
            : COMMON_APP_FILE_UPLOAD_TOTAL_MAX;
        if (request.totalSize != 0 && request.totalSize > uploadLimit) {
            errorCode = 8;
            return false;
        }
        size_t freeBytes = 0;
        const size_t requiredBytes = request.totalSize != 0
            ? request.totalSize : uploadLimit;
        if (products && (!commonAppFileFreeBytes(freeBytes) ||
                         freeBytes < requiredBytes)) {
            errorCode = 8;
            return false;
        }
        // Refuse to start if a stale temporary file cannot be removed. This
        // prevents a failed cleanup from being silently carried into another
        // upload context; the previous committed catalog remains untouched.
        if (!commonAppFileRemove(temporaryPath) ||
            !commonAppFileOpenWrite(temporaryPath)) {
            errorCode = 6;
            return false;
        }
        expectedSizeKnown = request.totalSize != 0;
        expectedBytes = expectedSizeKnown ? request.totalSize : uploadLimit;
        writtenBytes = 0;
        active = true;
        return true;
    }

    if (request.event == CommonAppFileUploadEvent::ABORT) {
        if (!clearActiveUpload()) {
            errorCode = 10;
            return false;
        }
        return true;
    }

    if (!active) {
        errorCode = 7;
        return false;
    }

    if (request.event == CommonAppFileUploadEvent::WRITE)
    {
        if (writtenBytes > expectedBytes ||
            request.length > expectedBytes - writtenBytes) {
            errorCode = 8;
            return false;
        }
        const size_t written = commonAppFileWrite(request.data, request.length);
        if (written != request.length) {
            errorCode = 9;
            return false;
        }
        writtenBytes += written;
        return true;
    }

    if (request.event != CommonAppFileUploadEvent::FINISH) return false;
    commonAppFileClose();
    if (writtenBytes == 0 || (expectedSizeKnown && writtenBytes != expectedBytes)) {
        if (!clearActiveUpload()) errorCode = 10;
        return false;
    }

    size_t fileLength = 0;
    if (!commonAppFileOpenRead(temporaryPath, fileLength) ||
        (expectedSizeKnown && fileLength != expectedBytes)) {
        if (!clearActiveUpload()) errorCode = 10;
        return false;
    }

    bool parsed = true;
    if (catalogUpload) {
        scaleprinter::CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
        uint8_t count = 0;
        parsed = products
            ? scaleprinter::validateProductCatalogImport(
                scaleprinter::readCatalogByte, &reader, fileLength, count)
            : scaleprinter::parseTemplateCatalog(
                scaleprinter::readCatalogByte, &reader, fileLength,
                acceptUploadedTemplate, nullptr, count);
        parsed = parsed && !reader.failed;
    }
    commonAppFileClose();
    const bool replaced = parsed && (catalogUpload
        ? appCommitCatalogImport(temporaryPath, targetPath, backupPath)
        : commonAppFileCommitReplace(temporaryPath, targetPath));
    if (!replaced) {
        if (!clearActiveUpload()) errorCode = 10;
        return false;
    }

    active = false;
    expectedBytes = writtenBytes = 0;
    expectedSizeKnown = false;
    scaleprinter::loadCatalogSelections();
    return true;
}

inline bool appRecoverInterruptedUploads()
{
    // Reset any in-RAM upload state left by an APPLICATION worker restart.
    CommonAppFileUploadRequest abortRequest = {};
    abortRequest.event = CommonAppFileUploadEvent::ABORT;
    uint8_t ignoredError = 0;
    (void)appHandleFileUpload(abortRequest, ignoredError);

    // After a controller reboot the RAM state is gone, so recover any catalog
    // backup first, then remove incomplete temporary upload files.
    return scaleprinter::recoverInterruptedUploadFiles();
}

inline void appSetup()
{
    commonSetAppHeaderInfo("ScalePrinter v0.1.0-dev");

    const bool uploadRecoverySucceeded = appRecoverInterruptedUploads();
    if (!uploadRecoverySucceeded)
        Serial.println("ScalePrinter: interrupted upload recovery failed.");

    // Catalog files are accessed only by the APPLICATION worker. Keep only
    // the selected records in RAM; the full JSON files are parsed in chunks.
    scaleprinter::loadCatalogSelections();

    // A replacement worker may inherit module globals after the previous
    // worker exited without the cooperative appStop() cleanup.
    scaleprinter::prepareUartForApplicationSetup();

    const bool profileSupported = scaleprinter::applySelectedProfileConfig();
    if (!profileSupported)
    {
        // Unknown/incomplete profiles and unreadable/corrupt storage must not
        // be silently treated as a working scale connection.
        commonReportApplicationState(
            ApplicationLifecycleState::DEGRADED,
            scaleprinter::ERROR_SCALE_PROFILE_UNAVAILABLE
        );
        return;
    }

    const scaleprinter::ScaleApplicationConfig& config =
        scaleprinter::getApplicationConfig();
    if (!config.enabled ||
        !scaleprinter::startUart())
    {
        commonReportApplicationState(
            ApplicationLifecycleState::FAULTED,
            scaleprinter::ERROR_UART_ACQUIRE
        );
        return;
    }

    commonReportApplicationState(
        uploadRecoverySucceeded ? ApplicationLifecycleState::RUNNING
                                : ApplicationLifecycleState::DEGRADED,
        uploadRecoverySucceeded ? 0 : scaleprinter::ERROR_UPLOAD_RECOVERY);
}

inline void appLoop()
{
    if (!scaleprinter::isUartReady() || scaleprinter::receiveFaultReported)
        return;

    const uint32_t decodedBefore = scaleprinter::getDecodedWeightCount();
    const bool received = scaleprinter::getApplicationConfig().mode ==
        scaleprinter::ScaleTransmissionMode::REQUEST
        ? scaleprinter::servicePRIIRequest(millis())
        : scaleprinter::receiveAvailableBytes();
    if (!received)
    {
        scalePrinterPublishWeightSnapshot();
        scaleprinter::receiveFaultReported = true;
        commonReportApplicationState(
            ApplicationLifecycleState::FAULTED,
            scaleprinter::ERROR_UART_HANDLE
        );
        return;
    }

    scalePrinterPublishWeightSnapshot();

    const uint32_t decodedAfter = scaleprinter::getDecodedWeightCount();
    if (decodedAfter != decodedBefore &&
        decodedAfter != scalePrinterHandledWeightCount) {
        scalePrinterHandledWeightCount = decodedAfter;
        if (scaleprinter::hasStableWeight())
            (void)appPrintCurrentStableWeight();
    }
}

inline int appStop()
{
    if (!scaleprinter::stopUart()) {
        Serial.println("ScalePrinter: COMMON UART release failed.");
        return scaleprinter::ERROR_UART_RELEASE;
    }
    return 0;
}

inline bool scalePrinterHandleWebActionResponse(const char* action, const char* payload,
                               size_t payloadLength, uint8_t* output,
                               size_t outputCapacity, size_t& outputLength,
                               uint8_t& outputType)
{
    outputLength = 0;
    outputType = 0;
    if (action == nullptr || output == nullptr ||
        (payloadLength > 0 && payload == nullptr))
        return false;

    if (strcmp(action, "product-catalog-chunk") == 0) {
        if (payloadLength == 0 || payloadLength > 5 || outputCapacity < 5)
            return false;
        size_t offset = 0;
        for (size_t i = 0; i < payloadLength; ++i) {
            if (payload[i] < '0' || payload[i] > '9') return false;
            offset = offset * 10 + static_cast<size_t>(payload[i] - '0');
            if (offset > scaleprinter::PRODUCT_CATALOG_IMPORT_MAX_BYTES)
                return false;
        }
        size_t fileSize = 0;
        size_t bytesRead = 0;
        if (!commonAppFileReadAt(scaleprinter::PRODUCT_CATALOG_PATH, offset,
                                 output + 4,
                                 outputCapacity - 4 < 512 ? outputCapacity - 4 : 512,
                                 fileSize, bytesRead) ||
            fileSize == 0 ||
            fileSize > scaleprinter::PRODUCT_CATALOG_IMPORT_MAX_BYTES ||
            offset > fileSize || bytesRead == 0)
            return false;
        output[0] = static_cast<uint8_t>(fileSize);
        output[1] = static_cast<uint8_t>(fileSize >> 8);
        output[2] = static_cast<uint8_t>(fileSize >> 16);
        output[3] = static_cast<uint8_t>(fileSize >> 24);
        outputLength = bytesRead + 4;
        outputType = 3;
        return true;
    }

    if (strcmp(action, "template-preview") == 0) {
        if (payloadLength < 3 || payloadLength > 70 ||
            outputCapacity < 5) return false;
        const char* separator = static_cast<const char*>(
            memchr(payload, '|', payloadLength));
        if (separator == nullptr) return false;
        const size_t nameLength = static_cast<size_t>(separator - payload);
        const size_t offsetLength = payloadLength - nameLength - 1;
        if (nameLength == 0 || nameLength > 63 ||
            offsetLength == 0 || offsetLength > 6) return false;
        char filename[64] = {};
        memcpy(filename, payload, nameLength);
        if (!scaleprinter::catalogAssetNameValid(filename, true)) return false;
        size_t offset = 0;
        for (size_t i = 0; i < offsetLength; ++i) {
            const char digit = separator[1 + i];
            if (digit < '0' || digit > '9') return false;
            offset = offset * 10 + static_cast<size_t>(digit - '0');
            if (offset > COMMON_APP_FILE_UPLOAD_TOTAL_MAX) return false;
        }
        char path[80];
        const int pathLength = snprintf(path, sizeof(path), "/templates/%s", filename);
        if (pathLength <= 0 || static_cast<size_t>(pathLength) >= sizeof(path)) return false;
        size_t fileSize = 0;
        size_t bytesRead = 0;
        if (!commonAppFileReadAt(path, offset, output + 4,
                                 outputCapacity - 4 < 512 ? outputCapacity - 4 : 512,
                                 fileSize, bytesRead) ||
            fileSize == 0 || fileSize > COMMON_APP_FILE_UPLOAD_TOTAL_MAX ||
            offset > fileSize || bytesRead == 0) return false;
        output[0] = static_cast<uint8_t>(fileSize);
        output[1] = static_cast<uint8_t>(fileSize >> 8);
        output[2] = static_cast<uint8_t>(fileSize >> 16);
        output[3] = static_cast<uint8_t>(fileSize >> 24);
        outputLength = bytesRead + 4;
        outputType = 3;
        return true;
    }

    if (strcmp(action, "print-diagnostic") == 0) {
        if (payloadLength != 0 || outputCapacity < 1) return false;
        output[0] = static_cast<uint8_t>(scalePrinterLastPrintDiagnostic);
        outputLength = 1;
        if (scalePrinterLastPrintDiagnostic == scaleprinter::PrintDiagnostic::FILE_NOT_FOUND ||
            scalePrinterLastPrintDiagnostic == scaleprinter::PrintDiagnostic::FILE_OPEN_FAILED) {
            size_t pathLength = strlen(scalePrinterLastTemplatePath);
            if (pathLength > outputCapacity - 1) pathLength = outputCapacity - 1;
            if (pathLength != 0) memcpy(output + 1, scalePrinterLastTemplatePath, pathLength);
            outputLength += pathLength;
        }
        outputType = 4;
        return true;
    }

    // The catalog page needs only the selected identifier for these requests.
    if (strcmp(action, "product-current") == 0) {
        const scaleprinter::ProductRecord* current = scaleprinter::getSelectedProductRecord();
        if (payloadLength != 0 || current == nullptr ||
            outputCapacity < sizeof(current->id)) return false;
        memcpy(output, current->id, sizeof(current->id));
        outputLength = sizeof(current->id);
        outputType = 1;
        return true;
    }
    if (strcmp(action, "template-current") == 0) {
        const scaleprinter::TemplateRecord* current = scaleprinter::getSelectedTemplateRecord();
        if (payloadLength != 0 || current == nullptr ||
            outputCapacity < sizeof(current->id)) return false;
        memcpy(output, current->id, sizeof(current->id));
        outputLength = sizeof(current->id);
        outputType = 2;
        return true;
    }

    // Indexed catalog records are returned in bounded chunks. This preserves
    // the existing binary HTTP response while keeping the COMMON mailbox small.
    if (strcmp(action, "catalog-product-chunk") == 0 ||
        strcmp(action, "catalog-template-chunk") == 0) {
        if (payloadLength < 3 || payloadLength > 8 || outputCapacity < 5)
            return false;
        const char* separator = static_cast<const char*>(
            memchr(payload, '|', payloadLength));
        if (separator == nullptr) return false;
        const size_t indexLength = static_cast<size_t>(separator - payload);
        const size_t offsetLength = payloadLength - indexLength - 1;
        if (indexLength == 0 || indexLength > 2 ||
            offsetLength == 0 || offsetLength > 5) return false;
        uint8_t index = 0;
        for (size_t i = 0; i < indexLength; ++i) {
            if (payload[i] < '0' || payload[i] > '9') return false;
            index = static_cast<uint8_t>(index * 10 + payload[i] - '0');
        }
        size_t offset = 0;
        for (size_t i = 0; i < offsetLength; ++i) {
            const char digit = separator[1 + i];
            if (digit < '0' || digit > '9') return false;
            offset = offset * 10 + static_cast<size_t>(digit - '0');
        }

        const uint8_t* recordBytes = nullptr;
        size_t recordLength = 0;
        if (strcmp(action, "catalog-product-chunk") == 0) {
            if (index >= scaleprinter::CATALOG_MAX_PRODUCTS ||
                !scaleprinter::loadProductAtIndex(index, scaleprinter::catalogProductRecord))
                return false;
            recordBytes = reinterpret_cast<const uint8_t*>(
                &scaleprinter::catalogProductRecord);
            recordLength = sizeof(scaleprinter::ProductRecord);
        } else {
            if (index >= scaleprinter::CATALOG_MAX_TEMPLATES) return false;
            size_t bytesRead = 0;
            if (!scaleprinter::readTemplateAtIndexChunk(index, offset, output + 4,
                    outputCapacity - 4 < 512 ? outputCapacity - 4 : 512,
                    recordLength, bytesRead) || bytesRead == 0)
                return false;
            output[0] = static_cast<uint8_t>(recordLength);
            output[1] = static_cast<uint8_t>(recordLength >> 8);
            output[2] = static_cast<uint8_t>(recordLength >> 16);
            output[3] = static_cast<uint8_t>(recordLength >> 24);
            outputLength = bytesRead + 4;
            outputType = 3;
            return true;
        }

        if (offset > recordLength) return false;
        size_t chunkLength = recordLength - offset;
        if (chunkLength > outputCapacity - 4) chunkLength = outputCapacity - 4;
        if (chunkLength > 512) chunkLength = 512;
        output[0] = static_cast<uint8_t>(recordLength);
        output[1] = static_cast<uint8_t>(recordLength >> 8);
        output[2] = static_cast<uint8_t>(recordLength >> 16);
        output[3] = static_cast<uint8_t>(recordLength >> 24);
        memcpy(output + 4, recordBytes + offset, chunkLength);
        outputLength = chunkLength + 4;
        outputType = 3;
        return true;
    }

    return false;
}

inline bool scalePrinterHandleWebActionCommand(const char* action, const char* payload, size_t payloadLength)
{
    if (action != nullptr && strcmp(action, "template-clear") == 0)
        return payloadLength == 0 && scaleprinter::clearTemplateStorage();

    if (action != nullptr && strcmp(action, "template-delete") == 0) {
        if (payload == nullptr || payloadLength == 0 ||
            payloadLength >= scaleprinter::SELECTION_ID_CAPACITY)
            return false;
        char identifier[scaleprinter::SELECTION_ID_CAPACITY] = {};
        memcpy(identifier, payload, payloadLength);
        identifier[payloadLength] = '\0';
        return scaleprinter::deleteTemplateById(identifier);
    }

    if (action != nullptr && strcmp(action, "manual-print") == 0)
        return appPrintManualWeight(payload, payloadLength);

    if (action != nullptr &&
        (strcmp(action, "product-select") == 0 ||
         strcmp(action, "template-select") == 0)) {
        if (payload == nullptr || payloadLength == 0 ||
            payloadLength >= scaleprinter::SELECTION_ID_CAPACITY)
            return false;
        char identifier[scaleprinter::SELECTION_ID_CAPACITY] = {};
        memcpy(identifier, payload, payloadLength);
        identifier[payloadLength] = '\0';
        if (strcmp(action, "product-select") == 0)
            return scaleprinter::selectProductById(identifier);
        return scaleprinter::selectTemplateById(identifier);
    }

    if (!scaleprinter::profileSetLoaded ||
        !scaleprinter::scaleProfileSetValid(scaleprinter::applicationProfiles))
        return false;

    if (action != nullptr && strcmp(action, "scale-read") == 0)
        return payloadLength == 0 && scaleprinter::startPRIIRequest(millis());

    const bool uartWasRunning = scaleprinter::isUartReady();
    if (uartWasRunning && !scaleprinter::stopUart()) {
        commonReportApplicationState(
            ApplicationLifecycleState::FAULTED,
            scaleprinter::ERROR_UART_RELEASE
        );
        return false;
    }

    if (!scaleprinter::handleScaleProfileEditorAction(
            scaleprinter::applicationProfiles, action, payload, payloadLength)) {
        const bool restored = scaleprinter::applySelectedProfileConfig();
        if (restored && uartWasRunning &&
            !scaleprinter::startUart()) {
            commonReportApplicationState(
                ApplicationLifecycleState::FAULTED,
                scaleprinter::ERROR_UART_ACQUIRE
            );
        }
        return false;
    }

    if (!scaleprinter::saveProfiles()) {
        // A failed save leaves the previous commit marker authoritative.
        // Reload through the repository rather than retaining an unsaved edit.
        const bool loaded = scaleprinter::loadProfiles();
        const bool restored = loaded && scaleprinter::applySelectedProfileConfig();
        if (restored && uartWasRunning &&
            !scaleprinter::startUart()) {
            commonReportApplicationState(
                ApplicationLifecycleState::FAULTED,
                scaleprinter::ERROR_UART_ACQUIRE
            );
        } else if (!restored) {
            commonReportApplicationState(
                ApplicationLifecycleState::DEGRADED,
                scaleprinter::ERROR_SCALE_PROFILE_UNAVAILABLE
            );
        }
        return false;
    }

    const bool supported = scaleprinter::applySelectedProfileConfig();
    if (!supported) {
        commonReportApplicationState(
            ApplicationLifecycleState::DEGRADED,
            scaleprinter::ERROR_SCALE_PROFILE_UNAVAILABLE
        );
        return true;
    }

    // The worker must leave every successfully saved, supported profile in
    // an active runtime state. Do not gate reacquisition on the pre-edit
    // uartReady snapshot: a previously unavailable/stale UART must recover
    // here without requiring a controller reboot.
    if (!scaleprinter::startUart()) {
        commonReportApplicationState(
            ApplicationLifecycleState::FAULTED,
            scaleprinter::ERROR_UART_ACQUIRE
        );
        return false;
    }

    commonReportApplicationState(ApplicationLifecycleState::RUNNING, 0);
    return true;
}


inline bool appHandleWebAction(const char* action, const char* payload,
                               size_t payloadLength, uint8_t* response,
                               size_t responseCapacity, size_t& responseLength,
                               uint8_t& responseType)
{
    responseLength = 0;
    responseType = 0;
    if (scalePrinterHandleWebActionResponse(action, payload, payloadLength,
            response, responseCapacity, responseLength, responseType))
        return true;
    responseLength = 0;
    responseType = 0;
    return scalePrinterHandleWebActionCommand(action, payload, payloadLength);
}

// APPLICATION-owned catalog, template, and profile pages.
inline void appCatalogPage(bool products)
{
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, products ? "Products" : "Templates");
    html += "<h1>";
    html += products ? "Товары" : "Шаблоны этикеток";
    html += "</h1><p class='page-intro'>Нажмите карточку для выделения. Двойное нажатие — выбрать.</p>";
    html += "<section class='profile-card'><h2>";
    html += products ? "Загрузка базы товаров" : "Загрузка шаблонов этикеток";
    if (!products) html += "<p><a class='button' href='/templates/builder'>Сформировать шаблон</a></p>";
    html += "</h2><p class='profile-meta'>";
    html += products
        ? "Выберите файл каталога товаров в формате JSON. Имя файла может быть любым."
        : "Выберите каталог шаблонов в формате JSON и связанные файлы ZPL/изображений. Имена файлов могут быть любыми.";
    html += "</p><form id='catalog-upload-form'><input id='catalog-files' type='file' ";
    html += products ? "accept='.json,application/json' " : "multiple accept='.json,.zpl,.png,.jpg,.jpeg,.svg' ";
    html += "required><button type='submit'>Загрузить ";
    html += products ? "базу товаров" : "выбранные файлы";
    html += "</button></form><div id='upload-status' class='info' aria-live='polite'></div></section>";
    html += "<div id='catalog-status' class='info'>Загрузка каталога...</div>";
    if (!products)
        html += "<section class='profile-card'><h2>Керування сховищем</h2><button id='template-clear' type='button' class='danger'>Полностью очистить хранилище шаблонов</button><p class='profile-meta'>Удалит все шаблоны, связанные файлы ZPL и изображения, а также сбросит выбранный шаблон.</p></section>";
    html += "<div id='catalog-list'></div><p><a class='button' href='/application'>Назад к ScalePrinter</a></p>";
    html += "<style>.catalog-card{display:flex;gap:10px;padding:7px 9px;margin:5px 0;border:1px solid #d8dee8;border-radius:7px;background:#fff;cursor:pointer}.catalog-card.selected{border:2px solid #64748b;background:#f1f5f9}.catalog-card.current{border-color:#16a34a}.catalog-current{display:inline-flex;flex:0 0 auto;align-self:center;align-items:center;justify-content:center;width:max-content;min-width:0;margin:0;padding:3px 7px;border-radius:12px;background:#dcfce7;color:#166534;font-size:.8em;line-height:1.2;text-align:center;white-space:nowrap;box-sizing:border-box}.catalog-card img{width:88px;height:66px;object-fit:contain;background:#f8fafc}.catalog-meta{font-size:.86em;color:#5b6472}.product-details{white-space:pre-wrap;overflow-wrap:anywhere}.product-extra{margin-top:5px}.product-extra[hidden]{display:none}.product-details-toggle{margin-top:5px;padding:3px 9px;font-size:.82em;cursor:pointer}</style>";
    html += "<script>(function(){const products=";
    html += products ? "true" : "false";
    html += ";const form=document.getElementById('catalog-upload-form'),input=document.getElementById('catalog-files'),status=document.getElementById('upload-status');if(!form)return;form.addEventListener('submit',async e=>{e.preventDefault();const files=Array.from(input.files||[]);if(!files.length)return;const ext=f=>{const n=f.name.toLowerCase(),p=n.lastIndexOf('.');return p<0?'':n.slice(p);};if(products&&(files.length!==1||ext(files[0])!=='.json')){status.textContent='Выберите один файл каталога товаров в формате JSON';return;}if(!products&&files.some(f=>!['.json','.zpl','.png','.jpg','.jpeg','.svg'].includes(ext(f)))){status.textContent='Недопустимый тип файла. Разрешены JSON, ZPL и изображения';return;}if(!products&&files.filter(f=>ext(f)==='.json').length>1){status.textContent='Выберите только один JSON-файл каталога шаблонов';return;}form.querySelector('button').disabled=true;try{for(let i=0;i<files.length;i++){const file=files[i];status.textContent='Загрузка '+(i+1)+'/'+files.length+': '+file.name;const data=new FormData();data.append('file',file,file.name);const uploadPath=products?'/application/products-upload':'/application/templates-upload';const response=await fetch(uploadPath+'?size='+file.size,{method:'POST',body:data,cache:'no-store'});const result=await response.json();if(!response.ok||!result.ok){const stage=Number(result.stage||0),reason=({1:'авторизация',2:'размер файла',31:'неверный запрос START (имя, размер или тип каталога)',32:'канал COMMON → APPLICATION занят предыдущей операцией',33:'APPLICATION не принял запрос за 10 секунд',34:'APPLICATION отклонил запрос START',41:'APPLICATION: параметры START не прошли проверку',42:'APPLICATION: каталог должен иметь расширение .json',43:'APPLICATION: неподдерживаемый тип файла',44:'APPLICATION: не удалось создать папку шаблонов',45:'APPLICATION: не удалось удалить старый временный файл каталога',46:'APPLICATION: LittleFS не открыл новый временный файл для записи'})[stage]||({3:'ошибка передачи START',4:'ошибка записи данных',5:'ошибка завершения или проверки каталога',6:'передача прервана'})[stage]||('этап '+stage);throw Error('Не удалось загрузить '+file.name+' (HTTP '+response.status+', '+reason+')');} }status.textContent='Загрузка завершена. Проверяю каталог...';location.reload();}catch(error){status.textContent='Ошибка: '+error.message;}finally{form.querySelector('button').disabled=false;}});})();</script>";
    if (!products)
        html += "<script>(function(){const button=document.getElementById('template-clear'),status=document.getElementById('catalog-status');if(!button)return;button.addEventListener('click',async()=>{if(!confirm('Полностью очистить хранилище шаблонов? Будут удалены все записи, ZPL-файлы и изображения.'))return;button.disabled=true;status.textContent='Очистка хранилища шаблонов...';try{const p=new URLSearchParams({action:'template-clear',payload:''});const r=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:p});const a=await r.json();if(!r.ok||!a.ok)throw Error('Команда отклонена');for(let i=0;i<100;i++){await new Promise(x=>setTimeout(x,100));const q=await fetch('/application/action-status?sequence='+a.sequence,{cache:'no-store'}),v=await q.json();if(v.completed){if(!v.ok)throw Error('Не удалось полностью очистить хранилище');location.reload();return;}}throw Error('Истекло время ожидания');}catch(e){status.textContent='Ошибка очистки: '+e.message;button.disabled=false;}});})();</script>";
    html += "<script>(async()=>{const products=";
    html += products ? "true" : "false";
    html += R"HTML(;
const kind=products?'product':'template',list=document.getElementById('catalog-list'),status=document.getElementById('catalog-status');
let selected=null,currentId='';
function str(v){const n=v.indexOf(0);return new TextDecoder().decode(v.subarray(0,n<0?v.length:n));}
function field(b,o,n){return str(b.slice(o,o+n));}
async function requestProductCatalog(){
 let offset=0,total=0;const chunks=[];
 while(offset===0||offset<total){
  const response=await fetch('/application/catalog-item?kind=product-json&offset='+offset,{cache:'no-store'});
  if(!response.ok)throw Error('HTTP '+response.status+' при чтении каталога');
  const bytes=new Uint8Array(await response.arrayBuffer());
  if(bytes.length<5)throw Error('Некорректный блок каталога');
  const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),nextTotal=view.getUint32(0,true),chunk=bytes.subarray(4);
  if(!nextTotal||nextTotal>20480||!chunk.length||(total&&total!==nextTotal))throw Error('Нарушена целостность каталога');
  total=nextTotal;chunks.push(chunk);offset+=chunk.length;
  if(offset>total)throw Error('Размер каталога превышает объявленный');
 }
 if(offset!==total)throw Error('Получен не весь каталог');
 const joined=new Uint8Array(total);let at=0;for(const chunk of chunks){joined.set(chunk,at);at+=chunk.length;}
 const root=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(joined));
 const records=Array.isArray(root)?root:root&&Array.isArray(root.products)?root.products:null;
 if(!records)throw Error('В JSON не найден массив товаров');
 return records;
}
async function choose(card){
 status.textContent='Выбор...';
 const p=new URLSearchParams({action:products?'product-select':'template-select',payload:card.dataset.id});
 try{
  const r=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:p}),a=await r.json();
  if(!a.ok){status.textContent='Команда отклонена';return;}
  for(let i=0;i<100;i++){await new Promise(x=>setTimeout(x,100));const q=await fetch('/application/action-status?sequence='+a.sequence,{cache:'no-store'}),s=await q.json();if(s.completed){if(s.ok)location.href='/application';else status.textContent='Не удалось выбрать запись';return;}}
  status.textContent='Истекло время ожидания';
 }catch(e){status.textContent='Ошибка соединения: '+e.message;}
}
function addProduct(product){
 const card=document.createElement('div');card.className='catalog-card';card.dataset.id=String(product.id||'');
 if(!card.dataset.id)throw Error('У товара отсутствует ID');
 if(currentId&&card.dataset.id===currentId){card.classList.add('current');const badge=document.createElement('span');badge.className='catalog-current';badge.textContent='Выбран';card.append(badge);}
 const body=document.createElement('div'),title=document.createElement('b'),details=document.createElement('div');
 title.textContent=String(product.name||'Без названия');details.className='catalog-meta';
 const meta=[];if(product.productCode!==undefined)meta.push('Код товара: '+product.productCode);if(product.pricePerKg!==undefined&&product.pricePerKg!==null&&product.pricePerKg!=='')meta.push('Цена/кг: '+product.pricePerKg);
 details.textContent='ID: '+card.dataset.id+(meta.length?' · '+meta.join(' · '):'');
 body.append(title,details);
 const extra=document.createElement('div');extra.className='product-extra';extra.hidden=true;
 for(const [key,value] of Object.entries(product)){
  if(key==='id'||key==='name'||key==='productCode'||key==='pricePerKg')continue;
  const row=document.createElement('div');row.className='catalog-meta product-details';
  const rendered=value===null?'не задан':(typeof value==='object'?JSON.stringify(value):String(value));
  row.textContent=(key==='composition'?'Состав':key)+': '+rendered;extra.append(row);
 }
 if(extra.childNodes.length){
  const toggle=document.createElement('button');toggle.type='button';toggle.className='product-details-toggle';toggle.textContent='Показать остальные данные';
  toggle.addEventListener('click',event=>{event.stopPropagation();extra.hidden=!extra.hidden;toggle.textContent=extra.hidden?'Показать остальные данные':'Свернуть данные';});
  body.append(toggle,extra);
 }
 card.append(body);card.addEventListener('click',()=>{if(selected)selected.classList.remove('selected');selected=card;card.classList.add('selected');});
 card.addEventListener('dblclick',()=>choose(card));list.append(card);
}
try{
 const q=await fetch('/application/catalog-item?kind='+(products?'product':'template')+'&selected=1',{cache:'no-store'});
 if(q.ok){const current=new Uint8Array(await q.arrayBuffer());currentId=field(current,0,64);}
 if(products){
  const records=await requestProductCatalog();for(const product of records)addProduct(product);
 }else{
  for(let i=0;i<10;i++){
   const r=await fetch('/application/catalog-item?kind=template&index='+i,{cache:'no-store'});if(r.status===404)break;if(!r.ok)throw Error(r.status);
   const b=new Uint8Array(await r.arrayBuffer()),card=document.createElement('div');card.className='catalog-card';
   const id=field(b,0,64),name=field(b,64,256),meta=field(b,320,256),v=new DataView(b.buffer,b.byteOffset,b.byteLength),file=field(b,584,64),preview=field(b,648,64);
   card.dataset.id=id;if(currentId&&id===currentId){card.classList.add('current');const badge=document.createElement('span');badge.className='catalog-current';badge.textContent='Выбран';card.append(badge);}
   if(preview){const img=document.createElement('img');img.loading='lazy';img.alt='Предпросмотр '+name;img.src='/application/preview?name='+encodeURIComponent(preview);card.append(img);}
   const body=document.createElement('div'),title=document.createElement('b'),details=document.createElement('div');title.textContent=name;details.className='catalog-meta';details.textContent=meta+' · '+v.getInt32(576,true)+' × '+v.getInt32(580,true)+' мм · ZPL: '+file+(preview?' · Эскиз: '+preview:' · Эскиз не задан');body.append(title,details);card.append(body);
   card.addEventListener('click',()=>{if(selected)selected.classList.remove('selected');selected=card;card.classList.add('selected');});card.addEventListener('dblclick',()=>choose(card));list.append(card);
  }
 }
 status.textContent=list.children.length?'Записей: '+list.children.length:(products?'База товаров пуста. Выберите JSON-файл каталога выше.':'Каталог шаблонов пуст или недоступен.');
}catch(e){status.textContent='Ошибка чтения каталога: '+e.message;}
})();</script>)HTML";
    htmlFooterStream(html);
    html.finish();
}


inline void appSettingsPage()
{
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, "Настройка ScalePrinter");
    html += "<h1>Настройка</h1>";
    html += "<section class='profile-card'><h2>Товары</h2><p>Загрузка и выбор базы товаров.</p><a class='button' href='/products'>Настройка товаров</a></section>";
    html += "<section class='profile-card'><h2>Шаблоны этикеток</h2><p>Загрузка, создание и выбор шаблонов.</p><a class='button' href='/templates'>Настройка шаблонов</a></section>";
    html += "<p><a class='button' href='/application'>Назад к ScalePrinter</a></p>";
    htmlFooterStream(html);
    html.finish();
}

inline void appTemplateBuilderPage()
{
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, "Конструктор шаблонов");
    html += "<h1>Сформировать шаблон</h1>";
    html += "<p>Добавьте ZPL-файлы. Для каждой этикетки укажите размеры в миллиметрах. JSON будет сформирован в браузере. PNG/JPEG автоматически уменьшаются до JPEG не более 32 КБ, чтобы помещаться в файловую систему контроллера.</p>";
    html += "<section class='profile-card'><label for='builder-files'>Файлы ZPL (можно выбрать несколько)</label><input id='builder-files' type='file' accept='.zpl' multiple><p class='profile-meta'>Максимум 10 шаблонов.</p></section>";
    html += "<div style='overflow-x:auto'><table id='builder-table'><thead><tr><th>ZPL-файл</th><th>ID</th><th>Название</th><th>Ширина, мм</th><th>Высота, мм</th><th>Описание</th><th>Preview</th><th></th></tr></thead><tbody></tbody></table></div>";
    html += "<p><button id='builder-json' type='button'>Сформировать JSON</button> <button id='builder-upload' type='button' disabled>Загрузить каталог в контроллер</button></p>";
    html += "<textarea id='builder-output' rows='12' style='width:100%;font-family:monospace' readonly placeholder='Здесь появится JSON каталога'></textarea>";
    html += "<div id='builder-status' class='info' aria-live='polite'></div><p><a class='button' href='/templates'>Назад к шаблонам</a></p>";
    html += "<style>#builder-table{width:100%;border-collapse:collapse}#builder-table th,#builder-table td{padding:6px;border-bottom:1px solid #d8dee8;text-align:left}#builder-table input{min-width:85px;max-width:150px}#builder-table .file-name{overflow-wrap:anywhere;min-width:120px}</style>";
    html += R"HTML(<script>
(function(){
 const input=document.getElementById('builder-files'),body=document.querySelector('#builder-table tbody');
 const output=document.getElementById('builder-output'),status=document.getElementById('builder-status');
 const make=document.getElementById('builder-json'),upload=document.getElementById('builder-upload'),rows=[];
 function field(value,type){const td=document.createElement('td'),el=document.createElement('input');el.type=type||'text';el.value=value||'';td.append(el);return {td,el};}
 function addRow(file){
  if(rows.length>=10){status.textContent='Допускается не более 10 шаблонов';return;}
  if(!file.name.toLowerCase().endsWith('.zpl')){status.textContent='Пропущен файл не с расширением .zpl: '+file.name;return;}
  if(rows.some(r=>r.file.name.toLowerCase()===file.name.toLowerCase())){status.textContent='Файл с таким именем уже добавлен: '+file.name;return;}
  const tr=document.createElement('tr'),base=file.name.replace(/\.zpl$/i,'');
  const fileTd=document.createElement('td');fileTd.className='file-name';fileTd.textContent=file.name;tr.append(fileTd);
  const id=field('tpl_'+Date.now().toString(36)+'_'+(rows.length+1));tr.append(id.td);
  const name=field(base);tr.append(name.td);
  const width=field('','number');width.el.min='1';width.el.max='999';width.el.placeholder='58';tr.append(width.td);
  const height=field('','number');height.el.min='1';height.el.max='999';height.el.placeholder='60';tr.append(height.td);
  const description=field('');tr.append(description.td);
  const previewTd=document.createElement('td'),preview=document.createElement('input');preview.type='file';preview.accept='.png,.jpg,.jpeg,.svg,image/png,image/jpeg,image/svg+xml';previewTd.append(preview);tr.append(previewTd);
  const actionTd=document.createElement('td'),remove=document.createElement('button');remove.type='button';remove.textContent='Удалить';actionTd.append(remove);tr.append(actionTd);
  const row={file,id:id.el,name:name.el,width:width.el,height:height.el,description:description.el,preview,previewFile:null,previewBusy:false,tr};
  preview.addEventListener('change',async()=>{
   const selected=preview.files[0];row.previewFile=null;output.value='';upload.disabled=true;
   if(!selected){status.textContent='';return;}
   row.previewBusy=true;make.disabled=true;status.textContent='Подготовка preview: '+selected.name;
   try{
    if(/\.svg$/i.test(selected.name)){
     if(selected.size>32768)throw Error('SVG preview должен быть не больше 32 КБ');
     row.previewFile=selected;
    }else{
     const bitmap=await createImageBitmap(selected);
     const canvas=document.createElement('canvas'),ctx=canvas.getContext('2d');
     if(!ctx)throw Error('Не удалось подготовить изображение preview');
     let scale=Math.min(1,320/Math.max(bitmap.width,bitmap.height)),quality=0.72,blob=null;
     for(let attempt=0;attempt<8;attempt++){
      canvas.width=Math.max(1,Math.round(bitmap.width*scale));canvas.height=Math.max(1,Math.round(bitmap.height*scale));
      ctx.fillStyle='#fff';ctx.fillRect(0,0,canvas.width,canvas.height);ctx.drawImage(bitmap,0,0,canvas.width,canvas.height);
      blob=await new Promise(resolve=>canvas.toBlob(resolve,'image/jpeg',quality));
      if(blob&&blob.size<=32768)break;
      if(quality>0.48)quality-=0.1;else{scale*=0.8;quality=0.68;}
      blob=null;
     }
     bitmap.close();
     if(!blob||blob.size>32768)throw Error('Не удалось уменьшить preview до 32 КБ');
     const jpgName=selected.name.replace(/\.(png|jpe?g)$/i,'.jpg');
     row.previewFile=new File([blob],jpgName,{type:'image/jpeg'});
    }
    status.textContent='Preview подготовлен: '+row.previewFile.name+' ('+row.previewFile.size+' байт)';
   }catch(e){row.previewFile=null;status.textContent=e.message;}
   finally{row.previewBusy=false;make.disabled=false;}
  });
  remove.addEventListener('click',()=>{const i=rows.indexOf(row);if(i>=0)rows.splice(i,1);tr.remove();output.value='';upload.disabled=true;});
  rows.push(row);body.append(tr);output.value='';upload.disabled=true;
 }
 input.addEventListener('change',()=>{Array.from(input.files||[]).forEach(addRow);input.value='';});
 function build(){
  if(!rows.length)throw Error('Сначала добавьте ZPL-файлы');
  const ids=new Set(),templates=[];
  for(const r of rows){
   const id=r.id.value.trim(),name=r.name.value.trim(),w=Number(r.width.value),h=Number(r.height.value);
   if(!id||id.length>=64)throw Error('ID должен содержать от 1 до 63 символов');
   if(ids.has(id))throw Error('ID шаблонов должны быть уникальными: '+id);ids.add(id);
   if(!name||name.length>=256)throw Error('Название пустое или слишком длинное');
   if(!Number.isInteger(w)||w<1||w>999||!Number.isInteger(h)||h<1||h>999)throw Error('Для «'+name+'» задайте ширину и высоту целыми числами от 1 до 999 мм');
   if(r.previewBusy)throw Error('Дождитесь завершения подготовки preview');
   const p=r.previewFile;
   templates.push({id,name,description:r.description.value,width:w,height:h,file:r.file.name,preview:p?p.name:''});
  }
  return {templates};
 }
 make.addEventListener('click',()=>{try{output.value=JSON.stringify(build(),null,2);upload.disabled=false;status.textContent='JSON сформирован. Проверьте его перед загрузкой.';}catch(e){output.value='';upload.disabled=true;status.textContent=e.message;}});
 async function send(file){
  const data=new FormData();data.append('file',file,file.name);
  const response=await fetch('/application/templates-upload?size='+file.size,{method:'POST',body:data,cache:'no-store'});
  let result={};try{result=await response.json();}catch(_){}
  if(!response.ok||!result.ok){const stage=Number(result.stage||0),detail=Number(result.detail||0),reason=stage===4?({17:'APPLICATION: запрос записи без активного файла',18:'APPLICATION: превышен объявленный размер файла',19:'APPLICATION: LittleFS записала меньше байтов, чем получено'}[detail]||'APPLICATION не выполнила запись (код '+detail+')'):({41:'APPLICATION: неверные параметры START',42:'APPLICATION: ожидался JSON-каталог',43:'APPLICATION: неподдерживаемый тип файла',44:'APPLICATION: не удалось создать папку шаблонов',46:'APPLICATION: LittleFS не открыла временный файл'}[detail]||'этап '+stage+', код '+detail);throw Error('Ошибка загрузки '+file.name+' (HTTP '+response.status+': '+reason+')');}
 }
 upload.addEventListener('click',async()=>{
  try{
   const catalog=build();output.value=JSON.stringify(catalog,null,2);
   upload.disabled=true;make.disabled=true;
   const json=new Blob([output.value],{type:'application/json'}),jsonFile=new File([json],'templates.json',{type:'application/json'});
   const assets=[];rows.forEach(r=>{assets.push(r.file);if(r.previewFile)assets.push(r.previewFile);});
   const files=[jsonFile,...assets];
   for(let i=0;i<files.length;i++){status.textContent='Загрузка '+(i+1)+'/'+files.length+': '+files[i].name;await send(files[i]);}
   status.textContent='Файлы переданы. Контроллер проверит и сохранит каталог.';location.href='/templates';
  }catch(e){status.textContent=e.message;upload.disabled=false;make.disabled=false;}
 });
})();
</script>)HTML";
    htmlFooterStream(html);
    html.finish();
}

inline void appScaleProfilesPage()
{
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, "Профили весов");
    html += "<h1>Профили весов</h1>";
    html += "<p>Выберите профиль, соответствующий модели весов и формату передачи данных.</p>";
    html += "<p><a class='button' href='/application'>Назад к ScalePrinter</a></p>";
    html += "<p>Профили весов</p>";
    if (scaleprinter::profileSetLoaded) {
        const scaleprinter::ScaleProfileSet& profiles = scaleprinter::getApplicationProfiles();
        for (uint8_t i = 0; i < profiles.count; ++i) {
            const scaleprinter::ScaleProfile& profile = profiles.profiles[i];
            char idText[8];
            snprintf(idText, sizeof(idText), "%u", static_cast<unsigned>(profile.id));
            html += "<div class='profile-card'><div class='profile-title'>";
            html.writeEscaped(profile.manufacturer);
            html += " ";
            html.writeEscaped(profile.model);
            html += "</div><div class='profile-meta'>ID: ";
            html += static_cast<int>(profile.id);
            html += " | Скорость: ";
            html += static_cast<unsigned long>(profile.baud.value);
            html += "<br>Режим: ";
            if (profile.mode.value == scaleprinter::ScaleTransmissionMode::REQUEST)
                html += "По запросу";
            else
                html += "По стабилизации веса";
            if (profile.id == profiles.selectedId) html += "<br><b>Выбран</b>";
            html += "</div><div class='profile-actions'>";
            html += "<button type='button' data-profile-action='profile-select' data-profile-payload='";
            html += idText;
            html += "'>Выбрать</button>";
            if (profiles.count > 1) {
                html += "<button type='button' data-profile-action='profile-delete' data-profile-payload='";
                html += idText;
                html += "'>Удалить</button>";
            }
            html += "</div></div>";
        }
        html += "<form id='profile-add-form'><label>Добавить профиль из каталога</label><select name='preset'>";
        for (uint8_t i = 0; i < scaleprinter::SCALE_PROFILE_COUNT; ++i) {
            html += "<option value='";
            html += static_cast<int>(i);
            html += "'>";
            html.writeEscaped(scaleprinter::SCALE_PROFILE_CATALOG[i].model);
            html += "</option>";
        }
        html += "</select><button type='submit'>Добавить профиль</button></form>";

        const scaleprinter::ScaleProfile* selected = scaleprinter::getSelectedScaleProfile();
        if (selected != nullptr && selected->mode.defined &&
            selected->mode.value == scaleprinter::ScaleTransmissionMode::REQUEST) {
            html += "<button id='profile-scale-read-button' type='button'>Считать вес</button>";
            html += "<p id='profile-request-status' aria-live='polite'>REQUEST: ";
            switch (scaleprinter::getPRIIRequestState()) {
                case scaleprinter::ScaleRequestState::WAIT_ACK: html += "ожидание ACK"; break;
                case scaleprinter::ScaleRequestState::SEND_REQUEST: html += "отправка 0x11"; break;
                case scaleprinter::ScaleRequestState::WAIT_FRAME: html += "ожидание кадра"; break;
                case scaleprinter::ScaleRequestState::COMPLETE: html += "ответ получен"; break;
                case scaleprinter::ScaleRequestState::TIMEOUT: html += "тайм-аут"; break;
                case scaleprinter::ScaleRequestState::ERROR: html += "ошибка кадра/передачи"; break;
                default: html += "ожидание команды"; break;
            }
            html += "</p><p>Последний полученный вес: <b id='profile-request-weight'>— кг</b></p>";
            html += "<pre id='profile-request-log' style='max-height:180px;overflow-y:auto;white-space:pre-wrap;overflow-wrap:anywhere;padding:8px;background:#111;color:#eee;border-radius:6px' aria-live='polite'>Журнал REQUEST появится после запроса.</pre>";
        }
        if (selected != nullptr) {
            html += "<form id='profile-edit-form' data-profile-id='";
            html += static_cast<int>(selected->id);
            html += "'><h2>Изменить выбранный профиль</h2>";
            html += "<label>Производитель</label><input name='manufacturer' maxlength='15' required value='";
            html.writeEscaped(selected->manufacturer);
            html += "'><label>Модель</label><input name='model' maxlength='23' required value='";
            html.writeEscaped(selected->model);
            html += "'><input type='hidden' name='parser' value='";
            html += static_cast<int>(selected->parser);
            html += "'><label>Скорость UART</label><input name='baud' type='number' min='300' max='115200' required value='";
            html += static_cast<unsigned long>(selected->baud.value);
            html += "'><label>Data bits</label><select name='data'><option value='7'";
            if (selected->dataBits.value == 7) html += " selected";
            html += ">7</option><option value='8'";
            if (selected->dataBits.value == 8) html += " selected";
            html += ">8</option></select><label>Parity</label><select name='parity'>";
            for (uint8_t parity = 0; parity <= 2; ++parity) {
                html += "<option value='";
                html += static_cast<int>(parity);
                if (static_cast<uint8_t>(selected->parity.value) == parity) html += "' selected>";
                else html += "'>";
                html += static_cast<int>(parity);
                html += "</option>";
            }
            html += "</select><label>Stop bits</label><select name='stop'><option value='1'";
            if (selected->stopBits.value == scaleprinter::ScaleStopBits::ONE) html += " selected";
            html += ">1</option><option value='2'";
            if (selected->stopBits.value == scaleprinter::ScaleStopBits::TWO) html += " selected";
            html += ">2</option></select><label>Flow control</label><select name='flow'><option value='0'";
            if (!selected->flowControl.value) html += " selected";
            html += ">Off</option><option value='1'";
            if (selected->flowControl.value) html += " selected";
            html += ">On</option></select><label>Режим передачи</label><select id='profile-mode' name='mode'>";
            html += "<option value='1'";
            if (selected->mode.value == scaleprinter::ScaleTransmissionMode::STABLE) html += " selected";
            html += ">По стабилизации веса</option><option value='2'";
            if (selected->mode.value == scaleprinter::ScaleTransmissionMode::REQUEST) html += " selected";
            html += ">По запросу</option></select>";
            html += "<input type='hidden' id='profile-framing' name='framing' value='";
            html += static_cast<int>(selected->framing.value);
            html += "'><button type='submit'>Сохранить изменения</button></form>";
        }
        html += "<p id='profile-action-result' class='info'>Изменения выполняются в APPLICATION worker и сохраняются через A/B Storage.</p>";
    } else {
        html += "<div class='warning'>Каталог профилей недоступен: проверьте хранилище и выполните восстановление.</div>";
    }
    html += "<script>(function(){const requestButton=document.getElementById('profile-scale-read-button');if(requestButton){const requestStatus=document.getElementById('profile-request-status'),requestWeight=document.getElementById('profile-request-weight'),requestLog=document.getElementById('profile-request-log');let requestBusy=false,lastRequestLog='';requestButton.addEventListener('click',async()=>{if(requestBusy)return;requestBusy=true;requestButton.disabled=true;requestWeight.textContent='— кг';requestStatus.textContent='Запрос веса: отправка команды...';try{const response=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:'scale-read',payload:''})});const accepted=await response.json();if(!response.ok||!accepted.ok||!accepted.sequence)throw Error(accepted.error||'Контроллер не принял запрос');requestStatus.textContent='Запрос отправлен: ожидание ответа весов...';for(let i=0;i<120;i++){await new Promise(resolve=>setTimeout(resolve,100));const statusResponse=await fetch('/application/weight-status',{cache:'no-store',credentials:'same-origin'});if(!statusResponse.ok)throw Error('Не удалось получить состояние весов');const value=await statusResponse.json();if(!value||value.ok!==true)throw Error('Некорректный ответ контроллера');if(typeof value.requestDiagnostic==='string'&&value.requestDiagnostic!==lastRequestLog){lastRequestLog=value.requestDiagnostic;if(requestLog){requestLog.textContent=lastRequestLog||'Ожидание событий REQUEST...';requestLog.scrollTop=requestLog.scrollHeight;}}if(value.requestState===4){if(value.valid&&Number.isFinite(Number(value.weight)))requestWeight.textContent=Number(value.weight).toFixed(4)+' кг';requestStatus.textContent='Вес получен';return;}if(value.requestState===5){requestStatus.textContent='Тайм-аут: весы не ответили';return;}if(value.requestState===6){requestStatus.textContent='Ошибка обмена с весами';return;}if(value.requestState===1)requestStatus.textContent='Ожидание подтверждения весов (ACK)...';else if(value.requestState===2)requestStatus.textContent='Отправка команды чтения веса...';else if(value.requestState===3)requestStatus.textContent='Ожидание кадра веса...';}requestStatus.textContent='Ответ не получен за 12 секунд; проверьте соединение весов';}catch(error){requestStatus.textContent='Ошибка запроса: '+error.message;}finally{requestBusy=false;requestButton.disabled=false;}});}const result=document.getElementById('profile-action-result');async function send(action,payload){if(result)result.textContent='Выполняется...';const response=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:action,payload:payload})});const data=await response.json();if(!data.ok||!data.sequence){if(result)result.textContent='Команда отклонена: '+(data.error||'ошибка');return false;}for(let i=0;i<100;i++){await new Promise(r=>setTimeout(r,100));const status=await fetch('/application/action-status?sequence='+data.sequence,{cache:'no-store'});const state=await status.json();if(state.completed){if(!state.ok){if(result)result.textContent='Операция не выполнена';return false;}location.reload();return true;}}if(result)result.textContent='Истекло время ожидания команды';return false;}document.addEventListener('click',e=>{const b=e.target.closest('[data-profile-action]');if(b){let payload=b.dataset.profilePayload;if(b.dataset.profileAction==='manual-print'){const input=document.getElementById('manual-weight');payload=input?input.value:'';}send(b.dataset.profileAction,payload);}});for(const [id,action] of [['product-select-form','product-select'],['template-select-form','template-select']]){const form=document.getElementById(id);if(form)form.addEventListener('submit',e=>{e.preventDefault();send(action,new FormData(form).get('id'));});}const add=document.getElementById('profile-add-form');if(add)add.addEventListener('submit',e=>{e.preventDefault();send('profile-add',new FormData(add).get('preset'));});const edit=document.getElementById('profile-edit-form');if(edit){const parser=edit.querySelector('[name=parser]'),mode=edit.querySelector('[name=mode]'),framing=edit.querySelector('[name=framing]');function updateAutomaticSettings(){if(mode.value==='2'){parser.value='0';framing.value='3';}else{framing.value=parser.value==='0'?'1':'2';}}updateAutomaticSettings();mode.addEventListener('change',updateAutomaticSettings);edit.addEventListener('submit',e=>{e.preventDefault();const id=edit.dataset.profileId;const d=new FormData(edit);send('profile-update',[id,d.get('manufacturer'),d.get('model'),d.get('parser'),d.get('baud'),d.get('data'),d.get('parity'),d.get('stop'),d.get('flow'),d.get('mode'),d.get('framing')].join('|'));});}})();</script>";
    html += "<p><a class='button' href='/application'>Назад к ScalePrinter</a></p>";
    htmlFooterStream(html);
    html.finish();
}

inline void appWebPage()
{
    // The page contains live application state and must not be served from cache.
    commonWebSendHeader("Cache-Control", "no-store");
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, "Application");

    html += "<h1>ScalePrinter</h1>";
    html += "<p>Версия приложения: 0.1.0-dev</p>";
    html += "<p><a class='button' href='/application/settings'>Настройка</a></p>";
    html += "<section class='profile-card'><div class='profile-title'>Товар</div>";
    if (const scaleprinter::ProductRecord* product =
            scaleprinter::getSelectedProductRecord()) {
        html += "<div class='profile-meta'>Выбран: ";
        html.writeEscaped(product->name);
        html += " | Код: ";
        html.writeEscaped(product->productCode);
        html += " | Цена/кг: ";
        html.writeEscaped(product->pricePerKg);
        html += "</div>";
    } else {
        html += "<div class='profile-meta'>Товар не выбран</div>";
    }
    html += "</section>";
    html += "<section class='profile-card'><div class='profile-title'>Шаблон этикетки</div>";
    if (const scaleprinter::TemplateRecord* item =
            scaleprinter::getSelectedTemplateRecord()) {
        html += "<div class='profile-meta'>Выбран: ";
        html.writeEscaped(item->name);
        html += " | ";
        html += static_cast<int>(item->width);
        html += " × ";
        html += static_cast<int>(item->height);
        html += " мм</div>";
    } else {
        html += "<div class='profile-meta'>Шаблон не выбран</div>";
    }
    html += "</section>";
    html += "<section class='profile-card'><div class='profile-title'>Текущий вес</div>";
    html += "<div id='live-weight' class='profile-title'>— кг</div>";
    html += "<div id='live-weight-status' class='profile-meta' aria-live='polite'>Ожидание показания весов</div>";
    const scaleprinter::ScaleProfile* requestProfile =
        scaleprinter::getSelectedScaleProfile();
    if (requestProfile != nullptr && requestProfile->mode.defined &&
        requestProfile->mode.value == scaleprinter::ScaleTransmissionMode::REQUEST)
        html += "<button id='scale-read-button' type='button'>Считать вес</button>";
    html += "<label for='manual-weight'>Ручной вес, кг</label>";
    html += "<input id='manual-weight' type='text' inputmode='decimal' maxlength='9' placeholder='0.0000' value='0.0000'>";
    html += "<button type='button' data-profile-action='manual-print' data-profile-payload=''>Напечатать по введённому весу</button>";
    html += "<p id='print-result' class='info'>Результат последней ручной печати появится здесь.</p>";
    html += "<p class='profile-meta'>Ввод: 0.0000–9999.9999 кг. Печать со штрихкодом доступна до 9.999 кг.</p></section>";
    html += "<section class='profile-card'><div class='profile-title'>Профиль весов</div>";
    const scaleprinter::ScaleProfile* activeProfile = scaleprinter::getSelectedScaleProfile();
    if (activeProfile != nullptr) {
        html.writeEscaped(activeProfile->manufacturer);
        html += " ";
        html.writeEscaped(activeProfile->model);
        html += " | ";
        html += static_cast<unsigned long>(activeProfile->baud.value);
        html += " бод";
        html += "<p><a class='button' href='/scale-profiles'>Профили весов</a></p>";
    } else {
        html += "<div class='warning'>Профиль весов не выбран или недоступен.</div>";
        html += "<p><a class='button' href='/scale-profiles'>Открыть профили весов</a></p>";
    }
    html += "</section>";
    html += "<script>(function(){const weight=document.getElementById('live-weight'),state=document.getElementById('live-weight-status');let busy=false,requestInProgress=false;async function refreshWeight(){if(busy)return;busy=true;let requestTimeout=null;try{const controller=typeof AbortController==='function'?new AbortController():null;requestTimeout=controller?setTimeout(()=>controller.abort(),5000):null;const requestOptions={cache:'no-store',credentials:'same-origin'};if(controller)requestOptions.signal=controller.signal;const r=await fetch('/application/weight-status',requestOptions);if(r.status===401||r.status===403||r.redirected){state.textContent='Сессия истекла: войдите в систему повторно';return;}if(!r.ok){state.textContent='Ошибка HTTP: '+r.status;return;}const type=r.headers.get('content-type')||'';if(!type.includes('application/json')){state.textContent='Ответ контроллера не является JSON; проверьте авторизацию';return;}const v=await r.json();if(!v||v.ok!==true){state.textContent='Контроллер вернул ошибку состояния весов';return;}if(v.valid&&Number.isFinite(Number(v.weight))){weight.textContent=Number(v.weight).toFixed(4)+' кг';}else if(weight.textContent==='— кг'){weight.textContent='— кг';}if(!requestInProgress){if(v.requestMode&&v.requestState===5)state.textContent=v.timeoutPhase===1?'Нет подтверждения от весов (ACK). RX: '+v.rxBytes+' байт, последний: 0x'+Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase(): 'Весы подтвердили запрос, но ответный кадр не поступил. RX: '+v.rxBytes+' байт, последний: 0x'+Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase();else if(v.requestMode&&v.requestState===6)state.textContent='Ошибка обмена с весами. RX: '+v.rxBytes+' байт, последний: 0x'+Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase();else state.textContent=!v.uart?'UART весов недоступен':(!v.valid?'Ожидание показания весов':(v.stable?'Стабильное показание':'Вес получен, показание нестабильно'));}}catch(e){state.textContent='Нет сетевого ответа от контроллера';}finally{if(requestTimeout!==null)clearTimeout(requestTimeout);busy=false;setTimeout(refreshWeight,1000);}}refreshWeight();const readButton=document.getElementById('scale-read-button');if(readButton)readButton.addEventListener('click',async()=>{if(requestInProgress)return;requestInProgress=true;readButton.disabled=true;state.textContent='Запрос веса: ожидание ответа весов...';try{const response=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:'scale-read',payload:''})});const accepted=await response.json();if(!response.ok||!accepted.ok||!accepted.sequence)throw Error(accepted.error||'Не удалось отправить запрос весам');for(let i=0;i<120;i++){await new Promise(resolve=>setTimeout(resolve,100));const statusResponse=await fetch('/application/weight-status',{cache:'no-store',credentials:'same-origin'});if(!statusResponse.ok)throw Error('Не удалось получить состояние запроса');const v=await statusResponse.json();if(!v||v.ok!==true)throw Error('Некорректный ответ контроллера');if(v.valid&&Number.isFinite(Number(v.weight)))weight.textContent=Number(v.weight).toFixed(4)+' кг';if(v.requestState===4){state.textContent='Получено показание весов';return;}if(v.requestState===5){state.textContent=v.timeoutPhase===1?'Нет подтверждения от весов (ACK)':'Весы подтвердили запрос, но ответный кадр не поступил';state.textContent+='; RX: '+v.rxBytes+' байт, последний: 0x'+Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase();return;}if(v.requestState===6){state.textContent='Ошибка обмена с весами; RX: '+v.rxBytes+' байт, последний: 0x'+Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase();return;}}state.textContent='Ожидание ответа продолжается; проверьте подключение весов';}catch(error){state.textContent='Ошибка запроса: '+error.message;}finally{requestInProgress=false;readButton.disabled=false;}});document.addEventListener('click',async e=>{const b=e.target.closest('[data-profile-action=manual-print]');if(!b)return;const input=document.getElementById('manual-weight');const n=document.getElementById('print-result');const payload=input?input.value:'';b.disabled=true;if(n)n.textContent='Отправка команды...';try{const response=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:'manual-print',payload})});const accepted=await response.json();if(!response.ok||!accepted.ok||!accepted.sequence)throw Error(accepted.error||'Команда отклонена');if(n)n.textContent='Команда принята контроллером; ожидание результата печати...';for(let i=0;i<100;i++){await new Promise(resolve=>setTimeout(resolve,100));const statusResponse=await fetch('/application/action-status?sequence='+accepted.sequence,{cache:'no-store'});if(!statusResponse.ok)throw Error('Не удалось получить статус команды');const state=await statusResponse.json();if(state.completed){if(!state.ok){let message='Контроллер не выполнил печать';try{const diagnostic=await fetch('/application/catalog-item?kind=print-diagnostic',{cache:'no-store'});if(diagnostic.ok){const bytes=new Uint8Array(await diagnostic.arrayBuffer());const messages=['Нет ошибки','Некорректные параметры печати','Файл шаблона существует, но не удалось его открыть','ZPL-файл пустой или слишком короткий','В ZPL не найдена форма PRODUCT_NAME.ZPL','В ZPL не найдена форма WORKING.ZPL','Не удалось подключиться к принтеру по TCP','Ошибка чтения ZPL-файла из LittleFS','TCP передал не все данные','Ошибка TCP Flush','Ошибка закрытия TCP-соединения','Не удалось передать команду печати','Форма PRODUCT_NAME.ZPL повреждена или не завершена','Форма WORKING.ZPL повреждена или не завершена','Не удалось сформировать команду печати из данных товара и веса','Файл шаблона не найден в LittleFS'];const code=bytes[0];message=messages[code]||message;if((code===2||code===15)&&bytes.length>1)message+=': '+new TextDecoder().decode(bytes.subarray(1));}}catch(e){}throw Error(message);}if(n)n.textContent='Команда печати выполнена без ошибки передачи';return;}}throw Error('Истекло время ожидания результата печати');}catch(error){if(n)n.textContent='Ошибка печати: '+error.message;}finally{b.disabled=false;}});})();</script>";
    html += "<p>Диагностика последовательного интерфейса весов.</p>";
    html += "<div class='info'><b>ScalePrinter UART:</b><br>";
    html += scaleprinter::isUartReady() ? "Allocated<br>" : "Not allocated<br>";

    char receiveCount[16];
    snprintf(receiveCount, sizeof(receiveCount), "%lu",
             static_cast<unsigned long>(scaleprinter::getReceivedByteCount()));
    html += "Received bytes: ";
    html += receiveCount;
    char decodedCount[16];
    snprintf(decodedCount, sizeof(decodedCount), "%lu",
             static_cast<unsigned long>(scaleprinter::getDecodedWeightCount()));
    html += "<br>Decoded weights: ";
    html += decodedCount;
    char invalidCount[16];
    snprintf(invalidCount, sizeof(invalidCount), "%lu",
             static_cast<unsigned long>(scaleprinter::getInvalidFrameCount()));
    html += "<br>Invalid frames: ";
    html += invalidCount;
    char overflowCount[16];
    snprintf(overflowCount, sizeof(overflowCount), "%lu",
             static_cast<unsigned long>(scaleprinter::getLineOverflowCount()));
    html += "<br>Line overflows: ";
    html += overflowCount;
    if (scaleprinter::getDecodedWeightCount() > 0) {
        char weightText[24];
        snprintf(weightText, sizeof(weightText), "%.4f kg",
                 static_cast<double>(scaleprinter::getLatestWeightKg()));
        html += "<br>Last parsed weight: ";
        html += weightText;
        html += scaleprinter::hasStableWeight() ? " (stable)" : " (unstable)";
    }

    char lastByte[5];
    snprintf(lastByte, sizeof(lastByte), "%02X",
             static_cast<unsigned>(scaleprinter::getLastReceivedByte()));
    html += "<br>Last byte: ";
    html += lastByte;
    html += "<br>Recent bytes (oldest first):<br>";

    for (uint8_t i = 0; i < scaleprinter::getRecentByteCount(); ++i)
    {
        char byteText[4];
        snprintf(byteText, sizeof(byteText), "%02X ",
                 static_cast<unsigned>(scaleprinter::getRecentByte(i)));
        html += byteText;
    }
    html += "</div>";

    html += "<div class='info'><b>Device ID:</b><br>";
    html.writeEscaped(commonGetDeviceId());
    html += "<br><br><b>Wi-Fi:</b><br>";

    if (commonWiFiConnected())
    {
        html += "Connected<br>";
        html += commonGetIPAddress();
    }
    else
    {
        html += "Not connected";
    }

    html += "</div>";
    htmlFooterStream(html);
    html.finish();
}

static void handleScalePrinterProductsPage() { appCatalogPage(true); }
static void handleScalePrinterTemplatesPage() { appCatalogPage(false); }
static void handleScalePrinterProfilesPage() { appScaleProfilesPage(); }
static void handleScalePrinterSettingsPage() { appSettingsPage(); }
static void handleScalePrinterTemplateBuilderPage() { appTemplateBuilderPage(); }

static void handleScalePrinterWeightStatus()
{
    commonWebSendHeader("Cache-Control", "no-store");
    char response[768];
    const ScalePrinterWeightSnapshot snapshot = scalePrinterReadWeightSnapshot();
    size_t offset = static_cast<size_t>(snprintf(response, sizeof(response),
        "{\"ok\":true,\"uart\":%s,\"valid\":%s,\"stable\":%s,\"weight\":%.4f,\"requestMode\":%s,\"requestState\":%u,\"timeoutPhase\":%u,\"rxBytes\":%lu,\"lastByte\":%u,\"requestDiagnostic\":\"",
        snapshot.uartReady ? "true" : "false",
        snapshot.hasWeight ? "true" : "false",
        snapshot.stable ? "true" : "false",
        static_cast<double>(snapshot.weightKg),
        snapshot.requestMode ? "true" : "false",
        static_cast<unsigned>(snapshot.requestState),
        static_cast<unsigned>(snapshot.requestTimeoutPhase),
        static_cast<unsigned long>(snapshot.receivedBytes),
        static_cast<unsigned>(snapshot.lastByte)));
    for (size_t i = 0; i < sizeof(snapshot.requestDiagnostic) &&
         snapshot.requestDiagnostic[i] != '\0' && offset + 3 < sizeof(response); ++i) {
        const char ch = snapshot.requestDiagnostic[i];
        if (ch == '\n' || ch == '\r') {
            response[offset++] = '\\';
            response[offset++] = 'n';
        } else if (ch == '\\' || ch == '"') {
            response[offset++] = '\\';
            response[offset++] = ch;
        } else {
            response[offset++] = ch;
        }
    }
    if (offset + 3 < sizeof(response)) {
        response[offset++] = '"';
        response[offset++] = '}';
        response[offset] = '\0';
    } else {
        response[sizeof(response) - 1] = '\0';
    }
    commonWebSend(200, "application/json; charset=UTF-8", response);
}

static bool requestScalePrinterWebAction(const char* action, const char* payload,
                                         size_t payloadLength, size_t& responseLength,
                                         uint8_t& responseType,
                                         CommonApplicationWebActionState& finalState)
{
    uint32_t sequence = 0;
    responseLength = 0;
    responseType = 0;
    finalState = CommonApplicationWebActionState::EMPTY;
    if (!commonSubmitApplicationWebAction(action, payload, payloadLength, sequence))
        return false;
    const uint32_t startedAt = millis();
    do {
        finalState = commonGetApplicationWebActionState(sequence);
        if (finalState == CommonApplicationWebActionState::COMPLETED ||
            finalState == CommonApplicationWebActionState::FAILED)
            break;
        delay(1);
    } while (static_cast<uint32_t>(millis() - startedAt) < 5000);
    return finalState == CommonApplicationWebActionState::COMPLETED &&
        commonCopyApplicationWebActionResponse(sequence, scalePrinterWebActionResponse,
            sizeof(scalePrinterWebActionResponse), responseLength, responseType);
}

static void handleScalePrinterCatalogItem()
{
    if (!commonWebHasArg("kind")) {
        commonWebSend(400, "text/plain; charset=UTF-8", "missing kind");
        return;
    }

    const String kind = commonWebArg("kind");
    const bool selected = commonWebHasArg("selected") && commonWebArg("selected") == "1";
    const String indexText = commonWebHasArg("index") ? commonWebArg("index") : String();
    const String offsetText = commonWebHasArg("offset") ? commonWebArg("offset") : String();
    const char* action = nullptr;
    char payload[16] = {};
    size_t payloadLength = 0;
    bool indexedRecord = false;
    bool productRecord = false;

    if (kind == "product-json") {
        if (offsetText.length() == 0 || offsetText.length() > 5) {
            commonWebSend(400, "text/plain; charset=UTF-8", "invalid offset");
            return;
        }
        for (size_t i = 0; i < offsetText.length(); ++i) {
            if (offsetText[i] < '0' || offsetText[i] > '9') {
                commonWebSend(400, "text/plain; charset=UTF-8", "invalid offset");
                return;
            }
        }
        memcpy(payload, offsetText.c_str(), offsetText.length());
        payloadLength = offsetText.length();
        action = "product-catalog-chunk";
    } else if (kind == "print-diagnostic") {
        action = "print-diagnostic";
    } else if (selected) {
        if (kind == "product") action = "product-current";
        else if (kind == "template") action = "template-current";
    } else {
        if (indexText.length() == 0 || indexText.length() > 2) {
            commonWebSend(400, "text/plain; charset=UTF-8", "invalid index");
            return;
        }
        uint8_t index = 0;
        for (size_t i = 0; i < indexText.length(); ++i) {
            if (indexText[i] < '0' || indexText[i] > '9') {
                commonWebSend(400, "text/plain; charset=UTF-8", "invalid index");
                return;
            }
            index = static_cast<uint8_t>(index * 10 + indexText[i] - '0');
        }
        if (kind == "product" && index < scaleprinter::CATALOG_MAX_PRODUCTS) {
            action = "catalog-product-chunk";
            productRecord = true;
            indexedRecord = true;
        } else if (kind == "template" && index < scaleprinter::CATALOG_MAX_TEMPLATES) {
            action = "catalog-template-chunk";
            indexedRecord = true;
        }
        if (action != nullptr) {
            const int length = snprintf(payload, sizeof(payload), "%u|0", index);
            if (length <= 0 || static_cast<size_t>(length) >= sizeof(payload))
                action = nullptr;
            else payloadLength = static_cast<size_t>(length);
        }
    }

    if (action == nullptr) {
        commonWebSend(400, "text/plain; charset=UTF-8", "invalid catalog request");
        return;
    }

    if (indexedRecord) {
        const size_t expectedLength = productRecord
            ? sizeof(scaleprinter::ProductRecord)
            : sizeof(scaleprinter::TemplateRecord);
        const char* contentType = productRecord
            ? "application/x-ct-product" : "application/x-ct-template";
        size_t offset = 0;
        size_t totalSize = 0;
        bool responseStarted = false;
        while (!responseStarted || offset < totalSize) {
            const int payloadCount = snprintf(payload, sizeof(payload), "%u|%lu",
                static_cast<unsigned>(indexText.toInt()),
                static_cast<unsigned long>(offset));
            if (payloadCount <= 0 || static_cast<size_t>(payloadCount) >= sizeof(payload)) {
                if (!responseStarted)
                    commonWebSend(400, "text/plain; charset=UTF-8", "invalid catalog offset");
                else
                    commonWebAbortResponse();
                return;
            }
            size_t responseLength = 0;
            uint8_t responseType = 0;
            CommonApplicationWebActionState state;
            if (!requestScalePrinterWebAction(action, payload,
                    static_cast<size_t>(payloadCount), responseLength, responseType, state) ||
                responseType != 3 || responseLength < 5) {
                if (!responseStarted) {
                    const int status = state == CommonApplicationWebActionState::EMPTY ? 409 :
                        (state == CommonApplicationWebActionState::FAILED ? 404 : 503);
                    commonWebSend(status, "text/plain; charset=UTF-8",
                        state == CommonApplicationWebActionState::EMPTY
                            ? "application busy" : "catalog item unavailable");
                } else {
                    commonWebAbortResponse();
                }
                return;
            }
            const size_t chunkTotal = static_cast<size_t>(scalePrinterWebActionResponse[0]) |
                (static_cast<size_t>(scalePrinterWebActionResponse[1]) << 8) |
                (static_cast<size_t>(scalePrinterWebActionResponse[2]) << 16) |
                (static_cast<size_t>(scalePrinterWebActionResponse[3]) << 24);
            const size_t bytesRead = responseLength - 4;
            if (chunkTotal != expectedLength || bytesRead == 0 ||
                offset > chunkTotal || bytesRead > chunkTotal - offset) {
                if (!responseStarted)
                    commonWebSend(500, "text/plain; charset=UTF-8", "invalid catalog response");
                else
                    commonWebAbortResponse();
                return;
            }
            if (!responseStarted) {
                totalSize = chunkTotal;
                commonWebSetContentLength(totalSize);
                commonWebSend(200, contentType, "");
                responseStarted = true;
            } else if (chunkTotal != totalSize) {
                commonWebAbortResponse();
                return;
            }
            commonWebSendContent(scalePrinterWebActionResponse + 4, bytesRead);
            offset += bytesRead;
        }
        commonWebSendContent(nullptr, 0);
        return;
    }

    size_t responseLength = 0;
    uint8_t responseType = 0;
    CommonApplicationWebActionState state;
    if (!requestScalePrinterWebAction(action, payload, payloadLength,
            responseLength, responseType, state)) {
        const int status = state == CommonApplicationWebActionState::EMPTY ? 409 :
            (state == CommonApplicationWebActionState::FAILED ? 404 : 503);
        commonWebSend(status, "text/plain; charset=UTF-8",
            state == CommonApplicationWebActionState::EMPTY
                ? "application busy" : "catalog item unavailable");
        return;
    }

    const char* contentType = responseType == 1
        ? "application/x-ct-product"
        : (responseType == 3 || responseType == 4
            ? "application/octet-stream" : "application/x-ct-template");
    commonWebSetContentLength(responseLength);
    commonWebSend(200, contentType, "");
    commonWebSendContent(scalePrinterWebActionResponse, responseLength);
    commonWebSendContent(nullptr, 0);
}

static bool requestTemplatePreviewChunk(const char* filename, size_t offset,
                                        uint8_t* response, size_t responseCapacity,
                                        size_t& totalSize, size_t& bytesRead)
{
    char payload[80];
    const int payloadLength = snprintf(payload, sizeof(payload), "%s|%lu",
        filename, static_cast<unsigned long>(offset));
    if (payloadLength <= 0 || static_cast<size_t>(payloadLength) >= sizeof(payload))
        return false;
    uint32_t sequence = 0;
    if (!commonSubmitApplicationWebAction("template-preview", payload,
            static_cast<size_t>(payloadLength), sequence)) return false;
    const uint32_t startedAt = millis();
    CommonApplicationWebActionState state;
    do {
        state = commonGetApplicationWebActionState(sequence);
        if (state == CommonApplicationWebActionState::COMPLETED ||
            state == CommonApplicationWebActionState::FAILED) break;
        delay(1);
    } while (static_cast<uint32_t>(millis() - startedAt) < 5000);
    size_t responseLength = 0;
    uint8_t responseType = 0;
    if (state != CommonApplicationWebActionState::COMPLETED ||
        !commonCopyApplicationWebActionResponse(sequence, response, responseCapacity,
                                                responseLength, responseType) ||
        responseType != 3 || responseLength < 4) return false;
    totalSize = static_cast<size_t>(response[0]) |
        (static_cast<size_t>(response[1]) << 8) |
        (static_cast<size_t>(response[2]) << 16) |
        (static_cast<size_t>(response[3]) << 24);
    bytesRead = responseLength - 4;
    return totalSize > 0 && totalSize <= COMMON_APP_FILE_UPLOAD_TOTAL_MAX &&
           offset <= totalSize && bytesRead > 0 && bytesRead <= 512 &&
           bytesRead <= totalSize - offset;
}

static void handleScalePrinterPreview()
{
    if (!commonWebHasArg("name")) {
        commonWebSend(400, "text/plain; charset=UTF-8", "missing preview name");
        return;
    }
    const String name = commonWebArg("name");
    if (name.length() == 0 || name.length() > 63) {
        commonWebSend(400, "text/plain; charset=UTF-8", "invalid preview name");
        return;
    }
    char filename[64] = {};
    memcpy(filename, name.c_str(), name.length());
    const char* extension = strrchr(filename, '.');
    const bool imageExtension = extension != nullptr &&
        (strcasecmp(extension, ".png") == 0 ||
         strcasecmp(extension, ".jpg") == 0 ||
         strcasecmp(extension, ".jpeg") == 0 ||
         strcasecmp(extension, ".svg") == 0);
    if (!commonAppFileUploadFilenameValid(filename) || !imageExtension) {
        commonWebSend(400, "text/plain; charset=UTF-8", "invalid preview name");
        return;
    }

    size_t totalSize = 0;
    size_t bytesRead = 0;
    if (!requestTemplatePreviewChunk(filename, 0, scalePrinterWebActionResponse, sizeof(scalePrinterWebActionResponse),
                                     totalSize, bytesRead) || bytesRead == 0) {
        commonWebSend(404, "text/plain; charset=UTF-8", "preview unavailable");
        return;
    }

    const char* contentType = "application/octet-stream";
    if (extension != nullptr) {
        if (strcasecmp(extension, ".png") == 0) contentType = "image/png";
        else if (strcasecmp(extension, ".jpg") == 0 ||
                 strcasecmp(extension, ".jpeg") == 0) contentType = "image/jpeg";
        else if (strcasecmp(extension, ".svg") == 0) contentType = "image/svg+xml";
    }
    commonWebSendHeader("Cache-Control", "no-store");
    commonWebSetContentLength(totalSize);
    commonWebSend(200, contentType, "");
    commonWebSendContent(scalePrinterWebActionResponse + 4, bytesRead);

    size_t offset = bytesRead;
    while (offset < totalSize) {
        size_t nextTotal = 0;
        size_t nextBytes = 0;
        if (!requestTemplatePreviewChunk(filename, offset, scalePrinterWebActionResponse, sizeof(scalePrinterWebActionResponse),
                                         nextTotal, nextBytes) ||
            nextTotal != totalSize || nextBytes == 0) {
            commonWebAbortResponse();
            return;
        }
        commonWebSendContent(scalePrinterWebActionResponse + 4, nextBytes);
        offset += nextBytes;
    }
    commonWebSendContent(nullptr, 0);
}

inline void appRegisterWebRoutes()
{
    commonWebRegisterRoute("/products", CommonWebMethod::GET, handleScalePrinterProductsPage);
    commonWebRegisterRoute("/scale-profiles", CommonWebMethod::GET, handleScalePrinterProfilesPage);
    commonWebRegisterRoute("/templates", CommonWebMethod::GET, handleScalePrinterTemplatesPage);
    commonWebRegisterRoute("/application/settings", CommonWebMethod::GET, handleScalePrinterSettingsPage);
    commonWebRegisterRoute("/templates/builder", CommonWebMethod::GET, handleScalePrinterTemplateBuilderPage);
    commonWebRegisterRoute("/application/weight-status", CommonWebMethod::GET, handleScalePrinterWeightStatus);
    commonWebRegisterRoute("/application/catalog-item", CommonWebMethod::GET, handleScalePrinterCatalogItem);
    commonWebRegisterRoute("/application/preview", CommonWebMethod::GET, handleScalePrinterPreview);
    commonWebRegisterUploadRoute("/application/products-upload",
        static_cast<uint8_t>(ScalePrinterUploadContext::PRODUCTS));
    commonWebRegisterUploadRoute("/application/templates-upload",
        static_cast<uint8_t>(ScalePrinterUploadContext::TEMPLATES));
}
