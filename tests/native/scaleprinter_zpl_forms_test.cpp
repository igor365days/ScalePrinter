#include <cassert>
#include <cstring>
#include "../../applications/scaleprinter/scaleprinter_zpl_forms.h"

int main()
{
    const char source[] =
        "^XA^DFE:PRODUCT_NAME.ZPL^FS^FN1^FDName^FS^XZ"
        "^XA^DFE:WORKING.ZPL^FS^FN2^FDWeight^FS^XZ";
    scaleprinter::ZplFormRange product = {99, 99};
    scaleprinter::ZplFormRange working = {99, 99};

    assert(scaleprinter::locateStoredZplForm(
        reinterpret_cast<const uint8_t*>(source), sizeof(source) - 1,
        "PRODUCT_NAME.ZPL", product));
    assert(scaleprinter::locateStoredZplForm(
        reinterpret_cast<const uint8_t*>(source), sizeof(source) - 1,
        "WORKING.ZPL", working));

    assert(product.offset == 0);
    assert(product.length == strlen("^XA^DFE:PRODUCT_NAME.ZPL^FS^FN1^FDName^FS^XZ"));
    assert(working.offset == product.length);
    assert(working.length == strlen("^XA^DFE:WORKING.ZPL^FS^FN2^FDWeight^FS^XZ"));

    assert(!scaleprinter::locateStoredZplForm(
        reinterpret_cast<const uint8_t*>(source), sizeof(source) - 1,
        "MISSING.ZPL", product));
    assert(product.offset == 0 && product.length == 0);

    const char malformed[] = "^DFE:PRODUCT_NAME.ZPL^FS";
    assert(!scaleprinter::locateStoredZplForm(
        reinterpret_cast<const uint8_t*>(malformed), sizeof(malformed) - 1,
        "PRODUCT_NAME.ZPL", product));

    assert(!scaleprinter::locateStoredZplForm(nullptr, 10, "X.ZPL", product));

    // Exercise the exact streaming scanner used by the LittleFS transport.
    // Feed in 64-byte chunks and split each ZPL marker across chunk edges.
    char streamed[256];
    size_t used = 60;
    memset(streamed, 'P', used);
    const char streamedForm[] = "^XA^DFE:WORKING.ZPL^FS^FN2^FDWeight^FS^XZ";
    memcpy(streamed + used, streamedForm, sizeof(streamedForm) - 1);
    used += sizeof(streamedForm) - 1;

    scaleprinter::ZplFormStreamScanner scanner;
    assert(scanner.begin("WORKING.ZPL"));
    for (size_t offset = 0; offset < used; offset += 64) {
        const size_t count = (used - offset < 64) ? used - offset : 64;
        scanner.feed(reinterpret_cast<const uint8_t*>(streamed + offset), count);
    }
    scaleprinter::ZplFormRange streamedRange = {99, 99};
    assert(scanner.result(streamedRange));
    assert(streamedRange.offset == 60);
    assert(streamedRange.length == sizeof(streamedForm) - 1);

    scaleprinter::ZplFormStreamScanner missingEnd;
    assert(missingEnd.begin("WORKING.ZPL"));
    const char noEnd[] = "^XA^DFE:WORKING.ZPL^FS";
    missingEnd.feed(reinterpret_cast<const uint8_t*>(noEnd), sizeof(noEnd) - 1);
    assert(!missingEnd.result(streamedRange));

    scaleprinter::ZplFormStreamScanner noStart;
    assert(noStart.begin("WORKING.ZPL"));
    const char noXa[] = "^DFE:WORKING.ZPL^FS^XZ";
    noStart.feed(reinterpret_cast<const uint8_t*>(noXa), sizeof(noXa) - 1);
    assert(!noStart.result(streamedRange));
    return 0;
}
