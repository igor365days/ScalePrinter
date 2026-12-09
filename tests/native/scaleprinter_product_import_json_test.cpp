#include <assert.h>
#include <string>
#include <stdint.h>
#include "scaleprinter_product_import_json.h"

struct MemoryReader { const std::string* text; size_t offset; };
static bool readByte(void* context, uint8_t& value) {
    MemoryReader* r = static_cast<MemoryReader*>(context);
    if (!r || r->offset >= r->text->size()) return false;
    value = static_cast<uint8_t>((*r->text)[r->offset++]);
    return true;
}
static bool validate(const std::string& json, uint8_t& count) {
    MemoryReader reader = {&json, 0};
    return scaleprinter::validateProductCatalogImport(readByte, &reader,
                                                       json.size(), count);
}
int main() {
    uint8_t count = 0;
    std::string one = R"json([{"id":"p1","name":"Tea","composition":"leaf","pricePerKg":12.5,"productCode":"123456"}])json";
    assert(validate(one, count) && count == 1);

    std::string longName(6000, 'N');
    std::string longComposition(9000, 'C');
    std::string large = "[{\"id\":\"p2\",\"name\":\"" + longName +
        "\",\"composition\":\"" + longComposition +
        "\",\"pricePerKg\":\"12.50\",\"productCode\":\"654321\"}]";
    assert(large.size() < 20480);
    assert(validate(large, count) && count == 1);

    std::string unicode = R"json({"database":"ScalePrinter","products":[{"id":"p3","name":"\u041c\u044f\u0441\u043e \ud83d\ude00","composition":"line\ntext","productCode":"000001","pricePerKg":null}],"revision":2})json";
    assert(validate(unicode, count) && count == 1);

    std::string fifty = "[";
    for (unsigned i = 0; i < 50; ++i) {
        if (i) fifty += ",";
        fifty += "{\"id\":\"p\",\"name\":\"N\",\"productCode\":\"123456\"}";
    }
    fifty += "]";
    assert(validate(fifty, count) && count == 50);
    std::string fiftyOne = fifty;
    fiftyOne.insert(fiftyOne.size() - 1, ",{\"id\":\"p\",\"name\":\"N\",\"productCode\":\"123456\"}");
    assert(!validate(fiftyOne, count));

    assert(!validate("[{\"id\":\"p\",\"name\":\"\",\"productCode\":\"123456\"}]", count));
    assert(!validate("[{\"id\":\"p\",\"name\":\"N\",\"productCode\":\"12A456\"}]", count));
    assert(validate("[{\"id\":\"p\",\"name\":\"N\",\"productCode\":\"123456\"}]", count));
    assert(!validate("[{\"id\":\"p\",\"name\":\"N\",\"productCode\":\"123456\",}]", count));
    assert(!validate("[{\"id\":\"p\",\"name\":\"N\",\"productCode\":\"123456\"}]x", count));
    assert(!validate("[{\"id\":\"p\",\"name\":\"N\\q\",\"productCode\":\"123456\"}]", count));

    const std::string prefix = "[{\"id\":\"p\",\"name\":\"";
    const std::string suffix = "\",\"productCode\":\"123456\"}]";
    const size_t exactNameBytes = scaleprinter::PRODUCT_CATALOG_IMPORT_MAX_BYTES -
                                  prefix.size() - suffix.size();
    std::string exact = prefix + std::string(exactNameBytes, 'X') + suffix;
    assert(exact.size() == 20480 && validate(exact, count));
    std::string over = prefix + std::string(exactNameBytes + 1, 'X') + suffix;
    assert(over.size() == 20481 && !validate(over, count));
    assert(!validate("[{\"id\":\"p\",\"name\":\"\\ud800\",\"productCode\":\"123456\"}]", count));
    return 0;
}
