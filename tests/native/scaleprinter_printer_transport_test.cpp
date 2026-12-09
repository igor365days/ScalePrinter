#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct IPAddress
{
    uint8_t value[4];
    IPAddress(uint8_t a = 192, uint8_t b = 168, uint8_t c = 1, uint8_t d = 100)
        : value{a, b, c, d} {}
};

static const std::string storedFile =
    "HEADER-DATA-THAT-MUST-NOT-BE-SENT"
    "^XA^DFE:PRODUCT_NAME.ZPL^FS^FN1^FDProduct^FS^XZ"
    "BETWEEN-FORMS"
    "^XA^DFE:WORKING.ZPL^FS^FN2^FDWeight^FS^XZ";
static size_t fileCursor = 0;
static bool fileOpen = false;
static unsigned fileOpenCount = 0;
static unsigned fileCloseCount = 0;
static unsigned tcpConnectCount = 0;
static unsigned tcpReleaseCount = 0;
static unsigned delayCount = 0;
static unsigned tcpFlushCount = 0;
static std::vector<std::string> tcpSessions;
static int activeSession = -1;
static bool mockShortWrite = false;
static bool mockConnectFailure = false;
static bool mockFlushFailure = false;
static bool mockFileReadFailure = false;
static bool mockFileExists = true;
static bool mockFileOpenFailure = false;

inline bool commonAppFileExists(const char* path)
{
    assert(path != nullptr && std::strcmp(path, "/templates/test.zpl") == 0);
    return mockFileExists;
}

inline bool commonAppFileOpenRead(const char* path, size_t& length)
{
    assert(path != nullptr && std::strcmp(path, "/templates/test.zpl") == 0);
    assert(!fileOpen);
    if (mockFileOpenFailure) return false;
    fileOpen = true;
    fileCursor = 0;
    ++fileOpenCount;
    length = storedFile.size();
    return true;
}

inline int commonAppFileRead(uint8_t* destination, size_t capacity)
{
    if (!fileOpen || destination == nullptr || capacity == 0) return -1;
    if (mockFileReadFailure) return -1;
    const size_t remaining = storedFile.size() - fileCursor;
    const size_t count = remaining < capacity ? remaining : capacity;
    if (count == 0) return 0;
    std::memcpy(destination, storedFile.data() + fileCursor, count);
    fileCursor += count;
    return static_cast<int>(count);
}

inline bool commonAppFileClose()
{
    if (fileOpen) {
        fileOpen = false;
        ++fileCloseCount;
    }
    return true;
}

struct CommonTcpHandle { uint32_t generation; };

inline bool commonTcpConnect(IPAddress, uint16_t port, uint32_t timeout,
                             CommonTcpHandle& handle)
{
    assert(port == 9100);
    assert(timeout == 1500);
    assert(activeSession < 0);
    if (mockConnectFailure) return false;
    tcpSessions.push_back(std::string());
    activeSession = static_cast<int>(tcpSessions.size() - 1);
    ++tcpConnectCount;
    handle.generation = tcpConnectCount;
    return true;
}

inline size_t commonTcpWrite(const CommonTcpHandle& handle,
                             const uint8_t* data, size_t length)
{
    assert(activeSession >= 0 && handle.generation == tcpConnectCount);
    const size_t written = mockShortWrite && length != 0 ? length - 1 : length;
    tcpSessions[static_cast<size_t>(activeSession)].append(
        reinterpret_cast<const char*>(data), written);
    return written;
}

inline bool commonTcpFlush(const CommonTcpHandle& handle)
{
    ++tcpFlushCount;
    return activeSession >= 0 && handle.generation == tcpConnectCount &&
        !mockFlushFailure;
}

inline bool commonTcpRelease(CommonTcpHandle& handle)
{
    if (activeSession < 0 || handle.generation != tcpConnectCount) return false;
    activeSession = -1;
    handle.generation = 0;
    ++tcpReleaseCount;
    return true;
}

inline void delay(unsigned long) { ++delayCount; }

#include "../../applications/scaleprinter/scaleprinter_printer_transport.h"

int main()
{
    const std::string product =
        "^XA^DFE:PRODUCT_NAME.ZPL^FS^FN1^FDProduct^FS^XZ";
    const std::string working =
        "^XA^DFE:WORKING.ZPL^FS^FN2^FDWeight^FS^XZ";
    const uint8_t command[] = {'^','X','A','P','R','I','N','T','^','X','Z'};
    scaleprinter::PrintDiagnostic diagnostic = scaleprinter::PrintDiagnostic::NONE;

    assert(scaleprinter::sendStoredLabelFile(
        IPAddress(), 9100, "/templates/test.zpl", command, sizeof(command), diagnostic));

    assert(!fileOpen);
    assert(fileOpenCount == 4); // two scans and two bounded form transfers
    assert(fileCloseCount == fileOpenCount);
    assert(tcpConnectCount == 3);
    assert(tcpReleaseCount == 3);
    assert(delayCount == 3);
    assert(tcpSessions.size() == 3);
    assert(tcpSessions[0] == product);
    assert(tcpSessions[1] == working);
    assert(tcpSessions[2] == std::string(
        reinterpret_cast<const char*>(command), sizeof(command)));
    assert(tcpSessions[0].find("HEADER-DATA") == std::string::npos);
    assert(tcpSessions[1].find("BETWEEN-FORMS") == std::string::npos);

    // A short write of the first stored form must fail and release both
    // the file and TCP resources; the next form/print command must not run.
    tcpSessions.clear();
    mockShortWrite = true;
    const unsigned connectsBeforeShortWrite = tcpConnectCount;
    const unsigned flushesBeforeShortWrite = tcpFlushCount;
    const unsigned delaysBeforeShortWrite = delayCount;
    assert(!scaleprinter::sendStoredLabelFile(
        IPAddress(), 9100, "/templates/test.zpl", command, sizeof(command), diagnostic));
    assert(tcpConnectCount == connectsBeforeShortWrite + 1);
    assert(tcpFlushCount == flushesBeforeShortWrite);
    assert(delayCount == delaysBeforeShortWrite);
    assert(activeSession < 0 && !fileOpen);
    mockShortWrite = false;

    // A connection failure is propagated without opening a TCP session or
    // attempting to send subsequent forms/print command.
    tcpSessions.clear();
    mockConnectFailure = true;
    const unsigned connectsBeforeConnectFailure = tcpConnectCount;
    assert(!scaleprinter::sendStoredLabelFile(
        IPAddress(), 9100, "/templates/test.zpl", command, sizeof(command), diagnostic));
    assert(tcpConnectCount == connectsBeforeConnectFailure);
    assert(activeSession < 0 && !fileOpen);
    mockConnectFailure = false;

    // A failed flush is not reported as a successful print transmission.
    mockFlushFailure = true;
    assert(!scaleprinter::sendPrinterBytes(
        IPAddress(), 9100, command, sizeof(command), diagnostic));
    assert(activeSession < 0);
    mockFlushFailure = false;

    // A file read failure during form discovery prevents all TCP activity.
    mockFileReadFailure = true;
    const unsigned connectsBeforeReadFailure = tcpConnectCount;
    assert(!scaleprinter::sendStoredLabelFile(
        IPAddress(), 9100, "/templates/test.zpl", command, sizeof(command), diagnostic));
    assert(tcpConnectCount == connectsBeforeReadFailure);
    assert(!fileOpen && activeSession < 0);
    mockFileReadFailure = false;

    // Missing template is detected before opening and before any TCP activity.
    mockFileExists = false;
    const unsigned opensBeforeMissing = fileOpenCount;
    const unsigned connectsBeforeMissing = tcpConnectCount;
    assert(!scaleprinter::sendStoredLabelFile(
        IPAddress(), 9100, "/templates/test.zpl", command, sizeof(command), diagnostic));
    assert(diagnostic == scaleprinter::PrintDiagnostic::FILE_NOT_FOUND);
    assert(fileOpenCount == opensBeforeMissing);
    assert(tcpConnectCount == connectsBeforeMissing);
    assert(!fileOpen && activeSession < 0);
    mockFileExists = true;

    // Existing file that cannot be opened has a distinct diagnostic.
    mockFileOpenFailure = true;
    const unsigned connectsBeforeOpenFailure = tcpConnectCount;
    assert(!scaleprinter::sendStoredLabelFile(
        IPAddress(), 9100, "/templates/test.zpl", command, sizeof(command), diagnostic));
    assert(diagnostic == scaleprinter::PrintDiagnostic::FILE_OPEN_FAILED);
    assert(tcpConnectCount == connectsBeforeOpenFailure);
    assert(!fileOpen && activeSession < 0);
    mockFileOpenFailure = false;
    return 0;
}
