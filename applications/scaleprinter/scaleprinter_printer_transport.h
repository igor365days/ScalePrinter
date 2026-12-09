#pragma once

#include <stddef.h>
#include <stdint.h>

#include "scaleprinter_zpl_forms.h"

// APPLICATION worker transport. Template forms are located and transmitted
// from LittleFS in fixed-size chunks; the complete template is never copied
// into RAM. Each form and the print command use separate TCP sessions, as in
// the verified ScalePrinter v0.8 workflow.
namespace scaleprinter {

enum class PrintDiagnostic : uint8_t {
    NONE, INVALID_ARGUMENT, FILE_OPEN_FAILED, FILE_TOO_SHORT,
    FORM_PRODUCT_NOT_FOUND, FORM_WORKING_NOT_FOUND,
    PRINTER_CONNECT_FAILED, FILE_READ_FAILED, TCP_WRITE_INCOMPLETE,
    TCP_FLUSH_FAILED, TCP_RELEASE_FAILED, COMMAND_WRITE_FAILED,
    FORM_PRODUCT_INVALID, FORM_WORKING_INVALID, COMMAND_BUILD_FAILED,
    FILE_NOT_FOUND
};

inline const char* printDiagnosticText(PrintDiagnostic code)
{
    switch (code) {
    case PrintDiagnostic::NONE: return "OK";
    case PrintDiagnostic::INVALID_ARGUMENT: return "Некорректные параметры печати";
    case PrintDiagnostic::FILE_OPEN_FAILED: return "Файл шаблона существует, но не удалось его открыть";
    case PrintDiagnostic::FILE_NOT_FOUND: return "Файл шаблона не найден в LittleFS";
    case PrintDiagnostic::FILE_TOO_SHORT: return "ZPL-файл пустой или слишком короткий";
    case PrintDiagnostic::FORM_PRODUCT_NOT_FOUND: return "В ZPL не найдена форма PRODUCT_NAME.ZPL";
    case PrintDiagnostic::FORM_WORKING_NOT_FOUND: return "В ZPL не найдена форма WORKING.ZPL";
    case PrintDiagnostic::PRINTER_CONNECT_FAILED: return "Не удалось подключиться к принтеру по TCP";
    case PrintDiagnostic::FILE_READ_FAILED: return "Ошибка чтения ZPL-файла из LittleFS";
    case PrintDiagnostic::TCP_WRITE_INCOMPLETE: return "TCP передал не все данные";
    case PrintDiagnostic::TCP_FLUSH_FAILED: return "Ошибка TCP Flush";
    case PrintDiagnostic::TCP_RELEASE_FAILED: return "Ошибка закрытия TCP-соединения";
    case PrintDiagnostic::COMMAND_WRITE_FAILED: return "Не удалось передать команду печати";
    case PrintDiagnostic::FORM_PRODUCT_INVALID: return "Форма PRODUCT_NAME.ZPL повреждена или не завершена";
    case PrintDiagnostic::FORM_WORKING_INVALID: return "Форма WORKING.ZPL повреждена или не завершена";
    case PrintDiagnostic::COMMAND_BUILD_FAILED: return "Не удалось сформировать команду печати из данных товара и веса";
    }
    return "Неизвестная ошибка печати";
}

static const uint32_t PRINTER_TCP_CONNECT_TIMEOUT_MS = 1500;
static const uint16_t PRINTER_TCP_DEFAULT_PORT = 9100;
static const size_t PRINTER_FILE_CHUNK_SIZE = 64;

inline bool scanStoredZplForm(const char* path, const char* formName,
                              ZplFormRange& range, PrintDiagnostic& diagnostic)
{
    range.offset = range.length = 0;
    if (path == nullptr || formName == nullptr || formName[0] == '\0') {
        diagnostic = PrintDiagnostic::INVALID_ARGUMENT;
        return false;
    }

    if (!commonAppFileExists(path)) {
        diagnostic = PrintDiagnostic::FILE_NOT_FOUND;
        return false;
    }
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(path, fileLength)) {
        diagnostic = PrintDiagnostic::FILE_OPEN_FAILED;
        commonAppFileClose();
        return false;
    }
    if (fileLength < 6) {
        diagnostic = PrintDiagnostic::FILE_TOO_SHORT;
        commonAppFileClose();
        return false;
    }

    uint8_t buffer[PRINTER_FILE_CHUNK_SIZE];
    scaleprinter::ZplFormStreamScanner scanner;
    if (!scanner.begin(formName)) {
        commonAppFileClose();
        return false;
    }

    bool readFailed = false;
    while (scanner.absolute < fileLength && !scanner.complete && scanner.valid) {
        const int count = commonAppFileRead(buffer, sizeof(buffer));
        if (count <= 0) {
            readFailed = true;
            break;
        }
        scanner.feed(buffer, static_cast<size_t>(count));
    }

    const bool found = scanner.result(range);
    commonAppFileClose();
    if (!found) {
        if (readFailed || scanner.absolute < fileLength)
            diagnostic = PrintDiagnostic::FILE_READ_FAILED;
        else
            diagnostic = scanner.markerFound
                ? PrintDiagnostic::FORM_PRODUCT_INVALID
                : PrintDiagnostic::FORM_PRODUCT_NOT_FOUND;
    }
    return found;
}

inline bool sendPrinterBytes(IPAddress address, uint16_t port,
                             const uint8_t* data, size_t length,
                             PrintDiagnostic& diagnostic)
{
    if (data == nullptr || length == 0 || port == 0) {
        diagnostic = PrintDiagnostic::INVALID_ARGUMENT;
        return false;
    }
    CommonTcpHandle handle = {0};
    if (!commonTcpConnect(address, port, PRINTER_TCP_CONNECT_TIMEOUT_MS, handle)) {
        diagnostic = PrintDiagnostic::PRINTER_CONNECT_FAILED;
        return false;
    }
    const bool completeWrite = commonTcpWrite(handle, data, length) == length;
    if (!completeWrite) diagnostic = PrintDiagnostic::TCP_WRITE_INCOMPLETE;
    const bool flushed = completeWrite && commonTcpFlush(handle);
    if (!flushed && diagnostic == PrintDiagnostic::NONE)
        diagnostic = PrintDiagnostic::TCP_FLUSH_FAILED;
    if (flushed) delay(100);
    const bool released = commonTcpRelease(handle);
    if (!released && diagnostic == PrintDiagnostic::NONE)
        diagnostic = PrintDiagnostic::TCP_RELEASE_FAILED;
    return completeWrite && flushed && released;
}

inline bool sendStoredFormFile(IPAddress address, uint16_t port,
                               const char* path, const ZplFormRange& range,
                               PrintDiagnostic& diagnostic)
{
    if (range.length == 0 || port == 0) {
        diagnostic = PrintDiagnostic::INVALID_ARGUMENT;
        return false;
    }
    if (!commonAppFileExists(path)) {
        diagnostic = PrintDiagnostic::FILE_NOT_FOUND;
        return false;
    }
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(path, fileLength)) {
        diagnostic = PrintDiagnostic::FILE_OPEN_FAILED;
        commonAppFileClose();
        return false;
    }
    if (range.offset > fileLength || range.length > fileLength - range.offset) {
        diagnostic = PrintDiagnostic::INVALID_ARGUMENT;
        commonAppFileClose();
        return false;
    }

    uint8_t buffer[PRINTER_FILE_CHUNK_SIZE];
    size_t skip = range.offset;
    while (skip != 0) {
        const size_t request = skip < sizeof(buffer) ? skip : sizeof(buffer);
        const int count = commonAppFileRead(buffer, request);
        if (count <= 0) {
            diagnostic = PrintDiagnostic::FILE_READ_FAILED;
            commonAppFileClose();
            return false;
        }
        skip -= static_cast<size_t>(count);
    }

    CommonTcpHandle handle = {0};
    if (!commonTcpConnect(address, port, PRINTER_TCP_CONNECT_TIMEOUT_MS, handle)) {
        diagnostic = PrintDiagnostic::PRINTER_CONNECT_FAILED;
        commonAppFileClose();
        return false;
    }

    size_t remaining = range.length;
    bool completeWrite = true;
    while (remaining != 0) {
        const size_t request = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        const int count = commonAppFileRead(buffer, request);
        if (count <= 0 || commonTcpWrite(handle, buffer,
                static_cast<size_t>(count)) != static_cast<size_t>(count)) {
            diagnostic = count <= 0 ? PrintDiagnostic::FILE_READ_FAILED
                                     : PrintDiagnostic::TCP_WRITE_INCOMPLETE;
            completeWrite = false;
            break;
        }
        remaining -= static_cast<size_t>(count);
    }
    commonAppFileClose();

    const bool flushed = completeWrite && remaining == 0 && commonTcpFlush(handle);
    if (!flushed && diagnostic == PrintDiagnostic::NONE)
        diagnostic = PrintDiagnostic::TCP_FLUSH_FAILED;
    if (flushed) delay(100);
    const bool released = commonTcpRelease(handle);
    if (!released && diagnostic == PrintDiagnostic::NONE)
        diagnostic = PrintDiagnostic::TCP_RELEASE_FAILED;
    return completeWrite && remaining == 0 && flushed && released;
}

inline bool sendStoredLabelFile(IPAddress address, uint16_t port,
                                const char* templatePath,
                                const uint8_t* printCommand,
                                size_t printCommandLength,
                                PrintDiagnostic& diagnostic)
{
    diagnostic = PrintDiagnostic::NONE;
    if (templatePath == nullptr || printCommand == nullptr ||
        printCommandLength == 0 || port == 0) {
        diagnostic = PrintDiagnostic::INVALID_ARGUMENT;
        return false;
    }

    ZplFormRange productForm = {0, 0};
    ZplFormRange workingForm = {0, 0};
    if (!scanStoredZplForm(templatePath, "PRODUCT_NAME.ZPL", productForm, diagnostic)) {
        if (diagnostic == PrintDiagnostic::FORM_PRODUCT_INVALID)
            diagnostic = PrintDiagnostic::FORM_PRODUCT_INVALID;
        return false;
    }
    if (!scanStoredZplForm(templatePath, "WORKING.ZPL", workingForm, diagnostic)) {
        if (diagnostic == PrintDiagnostic::FORM_PRODUCT_INVALID)
            diagnostic = PrintDiagnostic::FORM_WORKING_INVALID;
        else if (diagnostic == PrintDiagnostic::FORM_PRODUCT_NOT_FOUND)
            diagnostic = PrintDiagnostic::FORM_WORKING_NOT_FOUND;
        return false;
    }

    if (!sendStoredFormFile(address, port, templatePath, productForm, diagnostic))
        return false;
    if (!sendStoredFormFile(address, port, templatePath, workingForm, diagnostic))
        return false;
    if (!sendPrinterBytes(address, port, printCommand, printCommandLength,
                          diagnostic))
        return false;
    return true;
}

} // namespace scaleprinter
