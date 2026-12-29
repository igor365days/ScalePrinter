#pragma once

#include <string.h>
#include <strings.h>

#include "ct_localization.h"
#include "scaleprinter_application.h"
#include "scale_profile_editor.h"
#include "scaleprinter_printer_transport.h"
#include "scaleprinter_print_command.h"
#include "scaleprinter_legacy_selection.h"
#include "scaleprinter_catalog_repository.h"
#include "scaleprinter_template_tar_storage.h"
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
    scalePrinterLastTemplatePath[0] = 0;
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
    static bool templateTarUpload = false;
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
        templateTarUpload = false;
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
        const bool tarFile =
            extension != nullptr && strcasecmp(extension, ".tar") == 0;
        templateTarUpload = false;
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
        } else if (request.context == static_cast<uint8_t>(ScalePrinterUploadContext::TEMPLATES) && tarFile) {
            catalogUpload = false;
            products = false;
            templateTarUpload = true;
            temporaryPath = scaleprinter::TEMPLATE_TAR_UPLOAD_PATH;
            targetPath = nullptr;
            backupPath = nullptr;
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
    const bool replaced = templateTarUpload
        ? scaleprinter::installTemplateTar(temporaryPath)
        : (parsed && (catalogUpload
            ? appCommitCatalogImport(temporaryPath, targetPath, backupPath)
            : commonAppFileCommitReplace(temporaryPath, targetPath)));
    if (!replaced) {
        if (!clearActiveUpload()) errorCode = 10;
        return false;
    }

    active = false;
    expectedBytes = writtenBytes = 0;
    expectedSizeKnown = false;
    templateTarUpload = false;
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

    if (strcmp(action, "template-export-chunk") == 0) {
        if (payload == nullptr || payloadLength < 3 || payloadLength > 56 ||
            outputCapacity < 516) return false;
        const char* separator = static_cast<const char*>(
            memchr(payload, '|', payloadLength));
        if (separator == nullptr) return false;
        const size_t idLength = static_cast<size_t>(separator - payload);
        const size_t offsetLength = payloadLength - idLength - 1;
        if (idLength == 0 || idLength > 47 || offsetLength == 0 ||
            offsetLength > 8) return false;
        char identifier[48] = {};
        memcpy(identifier, payload, idLength);
        size_t offset = 0;
        for (size_t i = 0; i < offsetLength; ++i) {
            const char digit = separator[1 + i];
            if (digit < '0' || digit > '9' ||
                offset > (SIZE_MAX - static_cast<size_t>(digit - '0')) / 10)
                return false;
            offset = offset * 10 + static_cast<size_t>(digit - '0');
        }
        size_t total = 0, bytesRead = 0;
        if (!scaleprinter::templateTarExportChunkById(identifier, offset,
                output + 4, outputCapacity - 4 < 512 ? outputCapacity - 4 : 512,
                total, bytesRead) || bytesRead == 0) return false;
        output[0] = static_cast<uint8_t>(total);
        output[1] = static_cast<uint8_t>(total >> 8);
        output[2] = static_cast<uint8_t>(total >> 16);
        output[3] = static_cast<uint8_t>(total >> 24);
        outputLength = bytesRead + 4;
        outputType = 3;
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

    const bool modeOnly = action != nullptr && strcmp(action, "profile-mode") == 0;
    const bool uartWasRunning = scaleprinter::isUartReady();
    scaleprinter::ScaleProfile previousModeProfile = {};
    int8_t previousModeIndex = -1;
    if (modeOnly) {
        previousModeIndex = scaleprinter::findScaleProfileIndex(
            scaleprinter::applicationProfiles,
            scaleprinter::applicationProfiles.selectedId);
        if (previousModeIndex < 0) return false;
        previousModeProfile =
            scaleprinter::applicationProfiles.profiles[static_cast<uint8_t>(previousModeIndex)];
    }

    if (uartWasRunning && !scaleprinter::stopUart()) {
        // stopUart invalidates a rejected local handle. Make one bounded
        // reacquisition attempt with the still-committed old configuration;
        // never begin a mode transition while release status is uncertain.
        const bool restored = scaleprinter::startUart();
        commonReportApplicationState(
            restored ? ApplicationLifecycleState::RUNNING
                     : ApplicationLifecycleState::FAULTED,
            restored ? 0 : scaleprinter::ERROR_UART_RELEASE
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

    if (modeOnly) {
        // Mode changes are a runtime transition, not just a catalog write:
        // validate and acquire the new protocol before committing it to A/B
        // storage. This prevents a saved mode that the worker could not start.
        const bool supported = scaleprinter::applySelectedProfileConfig();
        if (!supported || !scaleprinter::startUart()) {
            scaleprinter::applicationProfiles.profiles[
                static_cast<uint8_t>(previousModeIndex)] = previousModeProfile;
            const bool restored = scaleprinter::applySelectedProfileConfig();
            const bool restarted = restored &&
                (!uartWasRunning || scaleprinter::startUart());
            if (!restarted) {
                commonReportApplicationState(
                    ApplicationLifecycleState::FAULTED,
                    scaleprinter::ERROR_UART_ACQUIRE
                );
            } else if (!supported) {
                commonReportApplicationState(
                    ApplicationLifecycleState::DEGRADED,
                    scaleprinter::ERROR_SCALE_PROFILE_UNAVAILABLE
                );
            }
            return false;
        }

        if (!scaleprinter::saveProfiles()) {
            // The old A/B commit remains authoritative. Stop the temporary
            // runtime, reload that committed profile, and restore its UART
            // state before reporting failure to the browser.
            (void)scaleprinter::stopUart();
            const bool loaded = scaleprinter::loadProfiles();
            const bool restored = loaded && scaleprinter::applySelectedProfileConfig();
            const bool restarted = restored &&
                (!uartWasRunning || scaleprinter::startUart());
            if (!restarted) {
                commonReportApplicationState(
                    ApplicationLifecycleState::DEGRADED,
                    scaleprinter::ERROR_SCALE_PROFILE_UNAVAILABLE
                );
            }
            return false;
        }

        // startUart() resets the decoder's per-session count. Reset the
        // APPLICATION print-deduplication watermark too, or the first stable
        // frame can be mistaken for a frame handled in the previous mode.
        scalePrinterHandledWeightCount = 0;
        scalePrinterLastPrintDiagnostic = scaleprinter::PrintDiagnostic::NONE;
        scalePrinterLastTemplatePath[0] = 0;
        scalePrinterPublishWeightSnapshot();
        commonReportApplicationState(ApplicationLifecycleState::RUNNING, 0);
        return true;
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
    htmlHeaderStream(html, commonLocalizationTranslate(products ? "scaleprinter.page.products" : "scaleprinter.page.templates"));
    html += "<h1>";
    html.writeEscaped(commonLocalizationTranslate(products ? "scaleprinter.page.products" : "scaleprinter.page.templates"));
    html += "</h1><p class='page-intro'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.select_hint")); html += "</p>";
    html += "<section class='profile-card'><div class='profile-title'>";
    html.writeEscaped(commonLocalizationTranslate(products ? "scaleprinter.product.upload_title" : "scaleprinter.template.upload_title"));
    if (!products) { html += "<p><a class='button' href='/templates/builder'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.create")); html += "</a></p>"; }
    html += "</div><p class='profile-meta'>";
    html += products
        ? commonLocalizationTranslate("scaleprinter.product.upload_help")
         : commonLocalizationTranslate("scaleprinter.template.upload_help");
    html += "</p><form id='catalog-upload-form'><div class='catalog-file-picker'><label class='button' for='catalog-files'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.file.choose")); html += "</label><span id='catalog-file-name'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.file.none")); html += "</span><input class='catalog-file-native' id='catalog-files' type='file' ";
    html += products ? "accept='.json,application/json' " : "accept='.tar,application/x-tar,application/octet-stream' ";
    html += "required></div><button type='submit'>"; html.writeEscaped(commonLocalizationTranslate(products ? "scaleprinter.product.upload" : "scaleprinter.template.upload"));
    
    html += "</button></form><div id='upload-status' class='info' aria-live='polite'></div></section>";
    html += "<div id='catalog-status' class='info'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.product.loading")); html += "</div>";
    if (!products) {
        html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.storage_title")); html += "</div><button id='template-clear' type='button' class='danger'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.storage_clear")); html += "</button><p class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.storage_clear_help")); html += "</p></section>";
    }
    html += "<div id='catalog-list'></div><p><a class='button' href='/application'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.navigation.back")); html += "</a></p>";
    html += "<style>.catalog-file-picker{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin:8px 0}.catalog-file-native{position:absolute;width:1px;height:1px;opacity:.01}.catalog-file-picker span{min-width:0;overflow-wrap:anywhere}.catalog-card{display:flex;gap:10px;padding:7px 9px;margin:5px 0;border:1px solid #d8dee8;border-radius:7px;background:#fff;cursor:pointer;min-width:0;max-width:100%;width:100%;box-sizing:border-box}.catalog-card.selected{border:2px solid #64748b;background:#f1f5f9}.catalog-card.current{border-color:#16a34a}.catalog-current{display:inline-flex;flex:0 0 auto;align-self:center;align-items:center;justify-content:center;width:max-content;min-width:0;margin:0;padding:3px 7px;border-radius:12px;background:#dcfce7;color:#166534;font-size:.8em;line-height:1.2;text-align:center;white-space:nowrap;box-sizing:border-box}.catalog-card img{width:88px;height:66px;flex:0 0 88px;object-fit:contain;background:#f8fafc}.catalog-card>div{min-width:0;flex:1 1 auto;overflow-wrap:anywhere}#catalog-list{display:block;width:100%;max-width:700px;min-width:0;margin:0 auto;box-sizing:border-box;overflow:hidden}.catalog-meta{font-size:.86em;color:#5b6472}.product-details{white-space:pre-wrap;overflow-wrap:anywhere}.product-extra{margin-top:5px}.product-extra[hidden]{display:none}.product-details-toggle{margin-top:5px;padding:3px 9px;font-size:.82em;cursor:pointer}</style>";
    html += "<script>(function(){const tr=(key,values)=>{let text=commonTranslateKey('scaleprinter.'+key);if(values)for(const name of Object.keys(values))text=text.split('{'+name+'}').join(String(values[name]));return text;};const products=";
    html += products ? "true" : "false";
    html += ";const form=document.getElementById('catalog-upload-form'),input=document.getElementById('catalog-files'),fileName=document.getElementById('catalog-file-name'),status=document.getElementById('upload-status');if(!form)return;if(input&&fileName)input.addEventListener('change',()=>{fileName.textContent=input.files&&input.files.length?input.files[0].name:tr('file.none');});form.addEventListener('submit',async e=>{e.preventDefault();const files=Array.from(input.files||[]);if(!files.length)return;const ext=f=>{const n=f.name.toLowerCase(),p=n.lastIndexOf('.');return p<0?'':n.slice(p);};if(products&&(files.length!==1||ext(files[0])!=='.json')){status.textContent=tr('catalog.upload_invalid_products');return;}if(!products&&(files.length!==1||ext(files[0])!=='.tar')){status.textContent=tr('catalog.upload_invalid_type');return;}form.querySelector('button').disabled=true;try{for(let i=0;i<files.length;i++){const file=files[i];status.textContent=tr('catalog.uploading',{index:i+1,total:files.length,file:file.name});const data=new FormData();data.append('file',file,file.name);const uploadPath=products?'/application/products-upload':'/application/templates-upload';const response=await fetch(uploadPath+'?size='+file.size,{method:'POST',body:data,cache:'no-store'});const result=await response.json();if(!response.ok||!result.ok){const stage=Number(result.stage||0);const reason=({1:tr('catalog.upload_stage.auth'),2:tr('catalog.upload_stage.file_size'),31:tr('catalog.upload_stage.start_invalid'),32:tr('catalog.upload_stage.channel_busy'),33:tr('catalog.upload_stage.application_timeout'),34:tr('catalog.upload_stage.start_rejected'),41:tr('catalog.upload_stage.start_validation'),42:tr('catalog.upload_stage.json_required'),43:tr('catalog.upload_stage.file_type'),44:tr('catalog.upload_stage.folder_create'),45:tr('catalog.upload_stage.temp_remove'),46:tr('catalog.upload_stage.temp_open'),3:tr('catalog.upload_stage.start_transfer'),4:tr('catalog.upload_stage.write'),5:tr('catalog.upload_stage.finish'),6:tr('catalog.upload_stage.aborted')})[stage]||tr('catalog.upload_stage.unknown',{stage:stage,detail:Number(result.detail||0)});throw Error(tr('catalog.upload_error',{file:file.name,status:response.status,reason:reason}));} }status.textContent=tr('catalog.upload_done_check');location.reload();}catch(error){status.textContent=tr('catalog.upload_error_prefix',{error:error.message});}finally{form.querySelector('button').disabled=false;}});})();</script>";
    if (!products)
        html += "<script>(function(){const tr=(key,values)=>{let text=commonTranslateKey('scaleprinter.'+key);if(values)for(const name of Object.keys(values))text=text.split('{'+name+'}').join(String(values[name]));return text;};const button=document.getElementById('template-clear'),status=document.getElementById('catalog-status');if(!button)return;button.addEventListener('click',async()=>{if(!confirm(tr('catalog.clear_confirm')))return;button.disabled=true;status.textContent=tr('catalog.clearing');try{const p=new URLSearchParams({action:'template-clear',payload:''});const r=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:p});const a=await r.json();if(!r.ok||!a.ok)throw Error(tr('catalog.command_rejected'));for(let i=0;i<100;i++){await new Promise(x=>setTimeout(x,100));const q=await fetch('/application/action-status?sequence='+a.sequence,{cache:'no-store'}),v=await q.json();if(v.completed){if(!v.ok)throw Error(tr('catalog.clear_failed'));location.reload();return;}}throw Error(tr('catalog.timeout'));}catch(e){status.textContent=tr('catalog.clear_error',{error:e.message});button.disabled=false;}});})();</script>";
    html += "<script>(async()=>{const tr=(key,values)=>{let text=commonTranslateKey('scaleprinter.'+key);if(values)for(const name of Object.keys(values))text=text.split('{'+name+'}').join(String(values[name]));return text;};const products=";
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
  if(!response.ok)throw Error(tr('catalog.http_read_error',{status:response.status}));
  const bytes=new Uint8Array(await response.arrayBuffer());
  if(bytes.length<5)throw Error(tr('catalog.invalid_chunk'));
  const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),nextTotal=view.getUint32(0,true),chunk=bytes.subarray(4);
  if(!nextTotal||nextTotal>20480||!chunk.length||(total&&total!==nextTotal))throw Error(tr('catalog.integrity'));
  total=nextTotal;chunks.push(chunk);offset+=chunk.length;
  if(offset>total)throw Error(tr('catalog.size_exceeded'));
 }
 if(offset!==total)throw Error(tr('catalog.incomplete'));
 const joined=new Uint8Array(total);let at=0;for(const chunk of chunks){joined.set(chunk,at);at+=chunk.length;}
 const root=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(joined));
 const records=Array.isArray(root)?root:root&&Array.isArray(root.products)?root.products:null;
 if(!records)throw Error(tr('catalog.no_products_array'));
 return records;
}
async function choose(card){
 status.textContent=tr('catalog.select');
 const p=new URLSearchParams({action:products?'product-select':'template-select',payload:card.dataset.id});
 try{
  const r=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:p}),a=await r.json();
  if(!a.ok){status.textContent=tr('catalog.command_rejected');return;}
  for(let i=0;i<100;i++){await new Promise(x=>setTimeout(x,100));const q=await fetch('/application/action-status?sequence='+a.sequence,{cache:'no-store'}),s=await q.json();if(s.completed){if(s.ok)location.href='/application';else status.textContent=tr('catalog.select_failed');return;}}
  status.textContent=tr('catalog.timeout');
 }catch(e){status.textContent=tr('catalog.connection_error',{error:e.message});}
}
function addProduct(product){
 const card=document.createElement('div');card.className='catalog-card';card.dataset.id=String(product.id||'');
 if(!card.dataset.id)throw Error(tr('catalog.missing_product_id'));
 if(currentId&&card.dataset.id===currentId){card.classList.add('current');const badge=document.createElement('span');badge.className='catalog-current';badge.textContent=tr('catalog.selected_badge');card.append(badge);}
 const body=document.createElement('div'),title=document.createElement('b'),details=document.createElement('div');
 title.textContent=String(product.name||tr('catalog.unnamed_product'));details.className='catalog-meta';
 const meta=[];if(product.productCode!==undefined)meta.push(tr('catalog.product_code',{code:product.productCode}));if(product.pricePerKg!==undefined&&product.pricePerKg!==null&&product.pricePerKg!=='')meta.push(tr('catalog.price_kg',{price:product.pricePerKg}));
 details.textContent=tr('catalog.id_label',{id:card.dataset.id})+(meta.length?' · '+meta.join(' · '):'');
 body.append(title,details);
 const extra=document.createElement('div');extra.className='product-extra';extra.hidden=true;
 for(const [key,value] of Object.entries(product)){
  if(key==='id'||key==='name'||key==='productCode'||key==='pricePerKg')continue;
  const row=document.createElement('div');row.className='catalog-meta product-details';
  const rendered=value===null?tr('catalog.unset'):(typeof value==='object'?JSON.stringify(value):String(value));
  row.textContent=(key==='composition'?tr('catalog.composition'):key)+': '+rendered;extra.append(row);
 }
 if(extra.childNodes.length){
  const toggle=document.createElement('button');toggle.type='button';toggle.className='product-details-toggle';toggle.textContent=tr('catalog.show_details');
  toggle.addEventListener('click',event=>{event.stopPropagation();extra.hidden=!extra.hidden;toggle.textContent=extra.hidden?tr('catalog.show_details'):tr('catalog.hide_details');});
  body.append(toggle,extra);
 }
 if(manifest){const exportLink=document.createElement('a');exportLink.href='/application/template-export?id='+encodeURIComponent(id);exportLink.textContent=tr('catalog.export_tar');exportLink.className='button';exportLink.addEventListener('click',event=>event.stopPropagation());body.append(exportLink);}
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
   const id=field(b,0,64),name=field(b,64,256),meta=field(b,320,256),v=new DataView(b.buffer,b.byteOffset,b.byteLength),file=field(b,584,64),preview=field(b,648,64),manifest=field(b,712,64);
   card.dataset.id=id;if(currentId&&id===currentId){card.classList.add('current');const badge=document.createElement('span');badge.className='catalog-current';badge.textContent=tr('catalog.selected');card.append(badge);}
   if(preview){const img=document.createElement('img');img.loading='lazy';img.alt=tr('catalog.preview_alt',{name:name});img.src='/application/preview?name='+encodeURIComponent(preview);card.append(img);}
   const body=document.createElement('div'),title=document.createElement('b'),details=document.createElement('div');title.textContent=name;details.className='catalog-meta';details.textContent=meta+' · '+tr('catalog.dimensions',{width:v.getInt32(576,true),height:v.getInt32(580,true)})+' · '+tr('catalog.zpl_file',{file:file})+(preview?' · '+tr('catalog.preview_label',{file:preview}):' · '+tr('catalog.preview_absent'));body.append(title,details);card.append(body);
   card.addEventListener('click',()=>{if(selected)selected.classList.remove('selected');selected=card;card.classList.add('selected');});card.addEventListener('dblclick',()=>choose(card));list.append(card);
  }
 }
 status.textContent=list.children.length?tr('catalog.records_count',{count:list.children.length}):(products?tr('catalog.products_empty'):tr('catalog.templates_empty'));
}catch(e){status.textContent=tr('catalog.read_error',{error:e.message});}
})();</script>)HTML";
    htmlFooterStream(html);
    html.finish();
}


inline void appSettingsPage()
{
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, commonLocalizationTranslate("scaleprinter.page.settings"));
    html += "<h1>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.page.settings")); html += "</h1>";
    html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.page.products")); html += "</div><p>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.settings.products_help")); html += "</p><a class='button' href='/products'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.settings.products_action")); html += "</a></section>";
    html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.page.templates")); html += "</div><p>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.settings.templates_help")); html += "</p><a class='button' href='/templates'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.settings.templates_action")); html += "</a></section>";
    html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.page.profiles")); html += "</div><p>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.settings.profiles_help")); html += "</p><a class='button' href='/scale-profiles'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.settings.profiles_action")); html += "</a></section>";
    html += "<p><a class='button' href='/application'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.navigation.back")); html += "</a></p>";
    htmlFooterStream(html);
    html.finish();
}

inline void appTemplateBuilderPage()
{
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, commonLocalizationTranslate("scaleprinter.template.builder.title"));
    html += "<h1>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.builder.title")); html += "</h1>";
    html += "<p>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.builder.intro")); html += "</p>";
    html += "<section class='profile-card'><label for='builder-files'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.builder.files")); html += "</label><input id='builder-files' type='file' accept='.zpl' multiple><p class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.builder.limit")); html += "</p></section>";
    html += "<div style='overflow-x:auto'><table id='builder-table'><thead><tr><th>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.builder.table.file")); html += "</th><th>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.builder.table.id")); html += "</th><th>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.builder.table.name")); html += "</th><th>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.builder.table.width")); html += "</th><th>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.builder.table.height")); html += "</th><th>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.builder.table.description")); html += "</th><th>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.builder.table.preview")); html += "</th><th></th></tr></thead><tbody></tbody></table></div>";
    html += "<p><button id='builder-json' type='button'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.builder.generate_json")); html += "</button> <button id='builder-upload' type='button' disabled>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.builder.upload")); html += "</button></p>";
    html += "<textarea id='builder-output' rows='12' style='width:100%;font-family:monospace' readonly placeholder='"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.builder.output_placeholder")); html += "'></textarea>";
    html += "<div id='builder-status' class='info' aria-live='polite'></div><p><a class='button' href='/templates'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.navigation.back_templates")); html += "</a></p>";
    html += "<style>#builder-table{width:100%;border-collapse:collapse}#builder-table th,#builder-table td{padding:6px;border-bottom:1px solid #d8dee8;text-align:left}#builder-table input{min-width:85px;max-width:150px}#builder-table .file-name{overflow-wrap:anywhere;min-width:120px}</style>";
    html += R"HTML(<script>
(function(){
 const tr=(key,values)=>{let text=commonTranslateKey('scaleprinter.'+key);if(values)for(const name of Object.keys(values))text=text.split('{'+name+'}').join(String(values[name]));return text;};
 const input=document.getElementById('builder-files'),body=document.querySelector('#builder-table tbody');
 const output=document.getElementById('builder-output'),status=document.getElementById('builder-status');
 const make=document.getElementById('builder-json'),upload=document.getElementById('builder-upload'),rows=[];
 function field(value,type){const td=document.createElement('td'),el=document.createElement('input');el.type=type||'text';el.value=value||'';td.append(el);return {td,el};}
 function addRow(file){
  if(rows.length>=10){status.textContent=tr('builder.max_templates');return;}
  if(!file.name.toLowerCase().endsWith('.zpl')){status.textContent=tr('builder.invalid_zpl',{file:file.name});return;}
  if(rows.some(r=>r.file.name.toLowerCase()===file.name.toLowerCase())){status.textContent=tr('builder.duplicate_file',{file:file.name});return;}
  const tr=document.createElement('tr'),base=file.name.replace(/\.zpl$/i,'');
  const fileTd=document.createElement('td');fileTd.className='file-name';fileTd.textContent=file.name;tr.append(fileTd);
  const id=field('tpl_'+Date.now().toString(36)+'_'+(rows.length+1));tr.append(id.td);
  const name=field(base);tr.append(name.td);
  const width=field('','number');width.el.min='1';width.el.max='999';width.el.placeholder='58';tr.append(width.td);
  const height=field('','number');height.el.min='1';height.el.max='999';height.el.placeholder='60';tr.append(height.td);
  const description=field('');tr.append(description.td);
  const previewTd=document.createElement('td'),preview=document.createElement('input');preview.type='file';preview.accept='.png,.jpg,.jpeg,.svg,image/png,image/jpeg,image/svg+xml';previewTd.append(preview);tr.append(previewTd);
  const actionTd=document.createElement('td'),remove=document.createElement('button');remove.type='button';remove.textContent=tr('builder.remove');actionTd.append(remove);tr.append(actionTd);
  const row={file,id:id.el,name:name.el,width:width.el,height:height.el,description:description.el,preview,previewFile:null,previewBusy:false,tr};
  preview.addEventListener('change',async()=>{
   const selected=preview.files[0];row.previewFile=null;output.value='';upload.disabled=true;
   if(!selected){status.textContent='';return;}
   row.previewBusy=true;make.disabled=true;status.textContent=tr('builder.preview_prepare',{file:selected.name});
   try{
    if(/\.svg$/i.test(selected.name)){
     if(selected.size>32768)throw Error(tr('builder.preview_svg_limit'));
     row.previewFile=selected;
    }else{
     const bitmap=await createImageBitmap(selected);
     const canvas=document.createElement('canvas'),ctx=canvas.getContext('2d');
     if(!ctx)throw Error(tr('builder.preview_prepare_failed'));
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
     if(!blob||blob.size>32768)throw Error(tr('builder.preview_reduce_failed'));
     const jpgName=selected.name.replace(/\.(png|jpe?g)$/i,'.jpg');
     row.previewFile=new File([blob],jpgName,{type:'image/jpeg'});
    }
    status.textContent=tr('builder.preview_ready',{file:row.previewFile.name,bytes:row.previewFile.size});
   }catch(e){row.previewFile=null;status.textContent=e.message;}
   finally{row.previewBusy=false;make.disabled=false;}
  });
  remove.addEventListener('click',()=>{const i=rows.indexOf(row);if(i>=0)rows.splice(i,1);tr.remove();output.value='';upload.disabled=true;});
  rows.push(row);body.append(tr);output.value='';upload.disabled=true;
 }
 input.addEventListener('change',()=>{Array.from(input.files||[]).forEach(addRow);input.value='';});
 function build(){
  if(!rows.length)throw Error(tr('builder.add_files_first'));
  const ids=new Set(),templates=[];
  for(const r of rows){
   const id=r.id.value.trim(),name=r.name.value.trim(),w=Number(r.width.value),h=Number(r.height.value);
   if(!id||id.length>=64)throw Error(tr('builder.id_length'));
   if(ids.has(id))throw Error(tr('builder.ids_unique',{id:id}));ids.add(id);
   if(!name||name.length>=256)throw Error(tr('builder.name_length'));
   if(!Number.isInteger(w)||w<1||w>999||!Number.isInteger(h)||h<1||h>999)throw Error(tr('builder.dimensions',{name:name}));
   if(r.previewBusy)throw Error(tr('builder.preview_wait'));
   const p=r.previewFile;
   templates.push({id,name,description:r.description.value,width:w,height:h,file:r.file.name,preview:p?p.name:''});
  }
  return {templates};
 }
 make.addEventListener('click',()=>{try{output.value=JSON.stringify(build(),null,2);upload.disabled=false;status.textContent=tr('builder.json_ready');}catch(e){output.value='';upload.disabled=true;status.textContent=e.message;}});
 async function send(file){
  const data=new FormData();data.append('file',file,file.name);
  const response=await fetch('/application/templates-upload?size='+file.size,{method:'POST',body:data,cache:'no-store'});
  let result={};try{result=await response.json();}catch(_){}
  if(!response.ok||!result.ok){const stage=Number(result.stage||0),detail=Number(result.detail||0);const reason=(stage===4?({17:tr('catalog.upload_stage.write_no_file'),18:tr('catalog.upload_stage.size_exceeded'),19:tr('catalog.upload_stage.short_write')}[detail]||tr('catalog.upload_stage.write_failed',{code:detail})):({41:tr('catalog.upload_stage.invalid_start'),42:tr('catalog.upload_stage.json_expected'),43:tr('catalog.upload_stage.unsupported_type'),44:tr('catalog.upload_stage.folder_failed'),46:tr('catalog.upload_stage.temp_failed')}[detail]))||tr('catalog.upload_stage.unknown',{stage:stage,detail:detail});throw Error(tr('catalog.upload_error',{file:file.name,status:response.status,reason:reason}));}
 }
 upload.addEventListener('click',async()=>{
  try{
   const catalog=build();output.value=JSON.stringify(catalog,null,2);
   upload.disabled=true;make.disabled=true;
   const json=new Blob([output.value],{type:'application/json'}),jsonFile=new File([json],'templates.json',{type:'application/json'});
   const assets=[];rows.forEach(r=>{assets.push(r.file);if(r.previewFile)assets.push(r.previewFile);});
   const files=[jsonFile,...assets];
   for(let i=0;i<files.length;i++){status.textContent=tr('builder.uploading',{index:i+1,total:files.length,file:files[i].name});await send(files[i]);}
   status.textContent=tr('builder.upload_sent');location.href='/templates';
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
    htmlHeaderStream(html, commonLocalizationTranslate("scaleprinter.page.profiles"));
    html += "<h1>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.page.profiles")); html += "</h1>";
    html += "<p><a class='button' href='/application'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.navigation.back")); html += "</a></p>";
    if (scaleprinter::profileSetLoaded) {
        const scaleprinter::ScaleProfileSet& profiles = scaleprinter::getApplicationProfiles();
        const scaleprinter::ScaleProfile* selected = scaleprinter::getSelectedScaleProfile();

        if (selected != nullptr) {
            html += "<form class='profile-card' id='profile-edit-form' data-profile-id='";
            html += static_cast<int>(selected->id);
            html += "'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.selected")); html += "</div>";
            html += "<div style='display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px'>";
            html += "<div><label>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.manufacturer")); html += "</label><input name='manufacturer' maxlength='15' required value='";
            html.writeEscaped(selected->manufacturer);
            html += "'></div><div><label>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.model")); html += "</label><input name='model' maxlength='23' required value='";
            html.writeEscaped(selected->model);
            html += "'></div></div>";
            const bool stableModeSupported =
                selected->parser == scaleprinter::ParserId::PRII ||
                selected->parser == scaleprinter::ParserId::DBH ||
                selected->parser == scaleprinter::ParserId::DBIIE;
            const bool requestModeSupported =
                selected->parser == scaleprinter::ParserId::PRII;
            html += "<label>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode")); html += "</label><select id='profile-mode' name='mode'>";
            html += "<option value='1'";
            if (!stableModeSupported) html += " disabled";
            if (selected->mode.value == scaleprinter::ScaleTransmissionMode::STABLE) html += " selected";
            html += ">"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode_stable")); html += "</option><option value='2'";
            if (!requestModeSupported) html += " disabled";
            if (selected->mode.value == scaleprinter::ScaleTransmissionMode::REQUEST) html += " selected";
            html += ">"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode_request")); html += "</option></select>";
            html += "<button type='submit'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.save_changes")); html += "</button></form>";
        } else {
            html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.selected")); html += "</div><div class='warning'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.not_selected")); html += "</div></section>";
        }

        html += "<div class='profile-title' style='margin:8px 0 6px'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.list")); html += "</div>";
        for (uint8_t i = 0; i < profiles.count; ++i) {
            const scaleprinter::ScaleProfile& profile = profiles.profiles[i];
            char idText[8];
            snprintf(idText, sizeof(idText), "%u", static_cast<unsigned>(profile.id));
            const bool isSelected = profile.id == profiles.selectedId;
            html += isSelected
                ? "<div class='profile-card selected' style='padding:7px 9px;border:2px solid var(--accent,#2563eb);background:var(--surface,#f8fafc)'>"
                : "<div class='profile-card' style='padding:7px 9px'>";
            html += "<div style='display:flex;align-items:center;gap:7px'>";
            if (isSelected) {
                html += "<span aria-label='"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.catalog.selected")); html += "' style='font-weight:bold;min-width:24px;text-align:center'>✓</span>";
            } else {
                html += "<button type='button' data-profile-action='profile-select' data-profile-payload='";
                html += idText;
                html += "' aria-label='"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.select")); html += "'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.select")); html += "</button>";
            }
            html += "<div style='flex:1;min-width:0'><div class='profile-title'>";
            html.writeEscaped(profile.manufacturer);
            html += " ";
            html.writeEscaped(profile.model);
            html += "</div><div class='profile-meta'>";
            if (profile.mode.defined &&
                profile.mode.value == scaleprinter::ScaleTransmissionMode::REQUEST)
                html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode_request"));
            else
                html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode_stable"));
            html += "</div></div>";
            if (profiles.count > 1) {
                html += "<button type='button' data-profile-action='profile-delete' data-profile-payload='";
                html += idText;
                html += "' aria-label='"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.delete")); html += "'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.delete")); html += "</button>";
            }
            html += "</div></div>";
        }

        html += "<form id='profile-add-form'><label>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.add_from_catalog")); html += "</label><select name='preset'>";
        for (uint8_t i = 0; i < scaleprinter::SCALE_PROFILE_COUNT; ++i) {
            html += "<option value='";
            html += static_cast<int>(i);
            html += "'>";
            html.writeEscaped(scaleprinter::SCALE_PROFILE_CATALOG[i].model);
            html += "</option>";
        }
        html += "</select><button type='submit'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.add")); html += "</button></form>";

        html += "<p id='profile-action-result' class='info'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.status.profile_worker")); html += "</p>";
    } else {
        html += "<div class='warning'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.unavailable")); html += "</div>";
    }
        html += "<script>(function(){const tr=(key,values={})=>{let text=commonTranslateKey('scaleprinter.'+key);for(const name in values)text=text.split('{'+name+'}').join(String(values[name]));return text;};const result=document.getElementById('profile-action-result');async function send(action,payload){if(result)result.textContent=tr('profile.action_pending');const response=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:action,payload:payload})});const data=await response.json();if(!data.ok||!data.sequence){if(result)result.textContent=tr('profile.action_rejected',{error:data.error||tr('profile.action_error')});return false;}for(let i=0;i<100;i++){await new Promise(r=>setTimeout(r,100));const status=await fetch('/application/action-status?sequence='+data.sequence,{cache:'no-store'});const state=await status.json();if(state.completed){if(!state.ok){if(result)result.textContent=tr('profile.action_failed');return false;}location.reload();return true;}}if(result)result.textContent=tr('profile.action_timeout');return false;}document.addEventListener('click',e=>{const b=e.target.closest('[data-profile-action]');if(b){let payload=b.dataset.profilePayload;if(b.dataset.profileAction==='manual-print'){const input=document.getElementById('manual-weight');payload=input?input.value:'';}send(b.dataset.profileAction,payload);}});for(const [id,action] of [['product-select-form','product-select'],['template-select-form','template-select']]){const form=document.getElementById(id);if(form)form.addEventListener('submit',e=>{e.preventDefault();send(action,new FormData(form).get('id'));});}const add=document.getElementById('profile-add-form');if(add)add.addEventListener('submit',e=>{e.preventDefault();send('profile-add',new FormData(add).get('preset'));});const edit=document.getElementById('profile-edit-form');if(edit){edit.addEventListener('submit',e=>{e.preventDefault();const mode=edit.querySelector('[name=mode]');send('profile-mode',edit.dataset.profileId+'|'+mode.value);});}})();</script>";
    htmlFooterStream(html);
    html.finish();
}

inline void appWebPage()
{
    commonWebSendHeader("Cache-Control", "no-store");
    beginHtmlStreamResponse();
    HtmlStreamWriter html;
    htmlHeaderStream(html, commonLocalizationTranslate("scaleprinter.page.main"));

    html += "<h1>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.page.main")); html += "</h1>";
    html += "<p><a class='button' href='/application/settings'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.navigation.settings")); html += "</a></p>";

    html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.section.selected_scale")); html += "</div>";
    const scaleprinter::ScaleProfile* activeProfile = scaleprinter::getSelectedScaleProfile();
    if (activeProfile != nullptr) {
        html += "<div class='profile-meta'>";
        html.writeEscaped(activeProfile->manufacturer);
        html += " ";
        html.writeEscaped(activeProfile->model);
        html += "</div><div class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode")); html += ": ";
        if (activeProfile->mode.defined &&
            activeProfile->mode.value == scaleprinter::ScaleTransmissionMode::REQUEST)
            html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode_request_short"));
        else
            html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.mode_stable_short"));
        html += "</div>";
    } else {
        html += "<div class='warning'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.profile.not_selected")); html += "</div>";
    }
    html += "</section>";

    html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.section.template")); html += "</div>";
    if (const scaleprinter::TemplateRecord* item = scaleprinter::getSelectedTemplateRecord()) {
        html += "<div class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.product.selected")); html += ": ";
        html.writeEscaped(item->name);
        html += " | ";
        html += static_cast<int>(item->width);
        html += " × ";
        html += static_cast<int>(item->height);
        html += " мм</div>";
    } else {
        html += "<div class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.template.not_selected")); html += "</div>";
    }
    html += "</section>";

    html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.section.product")); html += "</div>";
    if (const scaleprinter::ProductRecord* product = scaleprinter::getSelectedProductRecord()) {
        html += "<div class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.product.selected")); html += ": ";
        html.writeEscaped(product->name);
        html += " | "; html.writeEscaped(commonLocalizationTranslate("scaleprinter.product.code_label")); html += " ";
        html.writeEscaped(product->productCode);
        html += " | "; html.writeEscaped(commonLocalizationTranslate("scaleprinter.product.price_per_kg")); html += " ";
        html.writeEscaped(product->pricePerKg);
        html += "</div>";
    } else {
        html += "<div class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.product.empty")); html += "</div>";
    }
    html += "</section>";

    html += "<section class='profile-card'><div class='profile-title'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.section.weight_print")); html += "</div>";
    html += "<div id='live-weight' class='profile-title'>— кг</div>";
    html += "<div id='live-weight-status' class='profile-meta' aria-live='polite'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.weight.waiting")); html += "</div>";
    const scaleprinter::ScaleProfile* requestProfile = scaleprinter::getSelectedScaleProfile();
    const bool requestMode = requestProfile != nullptr && requestProfile->mode.defined &&
        requestProfile->mode.value == scaleprinter::ScaleTransmissionMode::REQUEST;
    html += "<button id='scale-read-button' type='button'";
    if (!requestMode) html += " disabled";
    html += ">"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.weight.read")); html += "</button>";
    html += "<label for='manual-weight'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.weight.manual_label")); html += "</label>";
    html += "<input id='manual-weight' type='text' inputmode='decimal' maxlength='9' placeholder='"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.weight.manual_placeholder")); html += "' value='0.0000'>";
    html += "<button type='button' data-profile-action='manual-print' data-profile-payload=''>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.weight.print_manual")); html += "</button>";
    html += "<p id='print-result' class='info'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.weight.print_result")); html += "</p>";
    html += "<p class='profile-meta'>"; html.writeEscaped(commonLocalizationTranslate("scaleprinter.weight.range_hint")); html += "</p></section>";
        html += "<script>(function(){const weight=document.getElementById('live-weight'),state=document.getElementById('live-weight-status');let busy=false;const tr=(key,values={})=>{let text=commonTranslateKey('scaleprinter.'+key);for(const name in values)text=text.split('{'+name+'}').join(String(values[name]));return text;};async function refreshWeight(){if(busy)return;busy=true;let requestTimeout=null;try{const controller=typeof AbortController==='function'?new AbortController():null;requestTimeout=controller?setTimeout(()=>controller.abort(),5000):null;const requestOptions={cache:'no-store',credentials:'same-origin'};if(controller)requestOptions.signal=controller.signal;const r=await fetch('/application/weight-status',requestOptions);if(r.status===401||r.status===403||r.redirected){state.textContent=tr('weight.session_expired');return;}if(!r.ok){state.textContent=tr('weight.http_error',{status:r.status});return;}const type=r.headers.get('content-type')||'';if(!type.includes('application/json')){state.textContent=tr('weight.invalid_json');return;}const v=await r.json();if(!v||v.ok!==true){state.textContent=tr('weight.invalid_weight_state');return;}if(v.valid&&Number.isFinite(Number(v.weight))){weight.textContent=Number(v.weight).toFixed(4)+' кг';}else if(weight.textContent==='— кг'){weight.textContent='— кг';}if(v.requestMode&&v.requestState===5)state.textContent=v.timeoutPhase===1?tr('weight.request_ack_timeout',{bytes:v.rxBytes,byte:Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase()}): tr('weight.request_frame_timeout',{bytes:v.rxBytes,byte:Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase()});else if(v.requestMode&&v.requestState===6)state.textContent=tr('weight.request_exchange_error',{bytes:v.rxBytes,byte:Number(v.lastByte).toString(16).padStart(2,'0').toUpperCase()});else state.textContent=!v.uart?tr('weight.uart_unavailable'):(!v.valid?tr('weight.waiting'):(v.stable?tr('weight.stable'):tr('weight.unstable')));}catch(e){state.textContent=tr('weight.network_error');}finally{if(requestTimeout!==null)clearTimeout(requestTimeout);busy=false;setTimeout(refreshWeight,1000);}}refreshWeight();const readButton=document.getElementById('scale-read-button');if(readButton)readButton.addEventListener('click',async()=>{if(readButton.disabled)return;state.textContent=tr('weight.read_pending');try{const response=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:'scale-read',payload:''})});const accepted=await response.json();if(!response.ok||!accepted.ok||!accepted.sequence)throw Error(accepted.error||tr('weight.read_submit_failed'));}catch(error){state.textContent=tr('weight.read_error',{error:error.message});}});document.addEventListener('click',async e=>{const b=e.target.closest('[data-profile-action=manual-print]');if(!b)return;const input=document.getElementById('manual-weight');const n=document.getElementById('print-result');const payload=input?input.value:'';b.disabled=true;if(n)n.textContent=tr('weight.print_sending');try{const response=await fetch('/application/action',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({action:'manual-print',payload})});const accepted=await response.json();if(!response.ok||!accepted.ok||!accepted.sequence)throw Error(accepted.error||tr('weight.command_rejected'));if(n)n.textContent=tr('weight.print_accepted');for(let i=0;i<100;i++){await new Promise(resolve=>setTimeout(resolve,100));const statusResponse=await fetch('/application/action-status?sequence='+accepted.sequence,{cache:'no-store'});if(!statusResponse.ok)throw Error(tr('weight.print_status_failed'));const state=await statusResponse.json();if(state.completed){if(!state.ok){let message=tr('weight.print_failed');try{const diagnostic=await fetch('/application/catalog-item?kind=print-diagnostic',{cache:'no-store'});if(diagnostic.ok){const bytes=new Uint8Array(await diagnostic.arrayBuffer());const messages=[tr('weight.diagnostic.none'),tr('weight.diagnostic.invalid_argument'),tr('weight.diagnostic.file_open_failed'),tr('weight.diagnostic.file_too_short'),tr('weight.diagnostic.product_form_missing'),tr('weight.diagnostic.working_form_missing'),tr('weight.diagnostic.connect_failed'),tr('weight.diagnostic.file_read_failed'),tr('weight.diagnostic.tcp_write_incomplete'),tr('weight.diagnostic.tcp_flush_failed'),tr('weight.diagnostic.tcp_release_failed'),tr('weight.diagnostic.command_write_failed'),tr('weight.diagnostic.product_form_invalid'),tr('weight.diagnostic.working_form_invalid'),tr('weight.diagnostic.command_build_failed'),tr('weight.diagnostic.file_not_found')];const code=bytes[0];message=messages[code]||message;if((code===2||code===15)&&bytes.length>1)message+=': '+new TextDecoder().decode(bytes.subarray(1));}}catch(e){}throw Error(message);}if(n)n.textContent=tr('weight.print_success');return;}}throw Error(tr('weight.print_timeout'));}catch(error){if(n)n.textContent=tr('weight.print_error',{error:error.message});}finally{b.disabled=false;}});})();</script>";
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

static bool requestTemplateExportChunk(const char* identifier, size_t offset,
                                          uint8_t* response, size_t responseCapacity,
                                          size_t& totalSize, size_t& bytesRead)
{
    char payload[64];
    const int payloadLength = snprintf(payload, sizeof(payload), "%s|%lu",
        identifier, static_cast<unsigned long>(offset));
    if (payloadLength <= 0 ||
        static_cast<size_t>(payloadLength) >= sizeof(payload)) return false;
    uint32_t sequence = 0;
    if (!commonSubmitApplicationWebAction("template-export-chunk", payload,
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
        responseType != 3 || responseLength < 5) return false;
    totalSize = static_cast<size_t>(response[0]) |
        (static_cast<size_t>(response[1]) << 8) |
        (static_cast<size_t>(response[2]) << 16) |
        (static_cast<size_t>(response[3]) << 24);
    bytesRead = responseLength - 4;
    return totalSize > 0 && totalSize <= COMMON_APP_FILE_UPLOAD_TOTAL_MAX &&
           offset <= totalSize && bytesRead > 0 && bytesRead <= 512 &&
           bytesRead <= totalSize - offset;
}

static void handleScalePrinterTemplateExport()
{
    if (!commonWebHasArg("id")) {
        commonWebSend(400, "text/plain; charset=UTF-8", "missing template id");
        return;
    }
    const String requestedId = commonWebArg("id");
    if (requestedId.length() == 0 || requestedId.length() > 47) {
        commonWebSend(400, "text/plain; charset=UTF-8", "invalid template id");
        return;
    }
    char identifier[48] = {};
    memcpy(identifier, requestedId.c_str(), requestedId.length());
    for (size_t i = 0; i < requestedId.length(); ++i) {
        const char c = identifier[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) {
            commonWebSend(400, "text/plain; charset=UTF-8", "invalid template id");
            return;
        }
    }

    size_t totalSize = 0, bytesRead = 0;
    if (!requestTemplateExportChunk(identifier, 0, scalePrinterWebActionResponse,
            sizeof(scalePrinterWebActionResponse), totalSize, bytesRead) ||
        bytesRead == 0) {
        commonWebSend(404, "text/plain; charset=UTF-8", "template export unavailable");
        return;
    }
    char disposition[96];
    const int dispositionLength = snprintf(disposition, sizeof(disposition),
        "attachment; filename=\"%s.tar\"", identifier);
    if (dispositionLength <= 0 ||
        static_cast<size_t>(dispositionLength) >= sizeof(disposition)) {
        commonWebSend(400, "text/plain; charset=UTF-8", "invalid template id");
        return;
    }
    commonWebSendHeader("Content-Disposition", disposition);
    commonWebSendHeader("Cache-Control", "no-store");
    commonWebSetContentLength(totalSize);
    commonWebSend(200, "application/x-tar", "");
    commonWebSendContent(scalePrinterWebActionResponse + 4, bytesRead);

    size_t offset = bytesRead;
    while (offset < totalSize) {
        size_t nextTotal = 0, nextBytes = 0;
        if (!requestTemplateExportChunk(identifier, offset,
                scalePrinterWebActionResponse, sizeof(scalePrinterWebActionResponse),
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
    commonWebRegisterRoute("/application/template-export", CommonWebMethod::GET, handleScalePrinterTemplateExport);
    commonWebRegisterUploadRoute("/application/products-upload",
        static_cast<uint8_t>(ScalePrinterUploadContext::PRODUCTS));
    commonWebRegisterUploadRoute("/application/templates-upload",
        static_cast<uint8_t>(ScalePrinterUploadContext::TEMPLATES));
}
