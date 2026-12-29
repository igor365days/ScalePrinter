#include <assert.h>
#include <string.h>
#include <stdint.h>
#include "../../applications/scaleprinter/scaleprinter_catalog_json.h"

using namespace scaleprinter;

struct MemoryReader {
    const uint8_t* data;
    size_t length;
    size_t position;
};

static bool readMemoryByte(void* context, uint8_t& value) {
    MemoryReader* reader = static_cast<MemoryReader*>(context);
    if (reader == nullptr || reader->position >= reader->length) return false;
    value = reader->data[reader->position++];
    return true;
}

struct ProductCapture { ProductRecord item; unsigned calls; };
static bool captureProduct(const ProductRecord& item, void* context) {
    ProductCapture* capture = static_cast<ProductCapture*>(context);
    capture->item = item;
    ++capture->calls;
    return true;
}
struct TemplateCapture { TemplateRecord item; unsigned calls; };
static bool captureTemplate(const TemplateRecord& item, void* context) {
    TemplateCapture* capture = static_cast<TemplateCapture*>(context);
    capture->item = item;
    ++capture->calls;
    return true;
}

static bool parseProducts(const char* json, ProductCapture& capture,
                          uint8_t& count) {
    MemoryReader reader = {
        reinterpret_cast<const uint8_t*>(json), strlen(json), 0
    };
    return parseProductCatalog(readMemoryByte, &reader, reader.length,
                               captureProduct, &capture, count);
}

static bool parseTemplates(const char* json, TemplateCapture& capture,
                           uint8_t& count) {
    MemoryReader reader = {
        reinterpret_cast<const uint8_t*>(json), strlen(json), 0
    };
    return parseTemplateCatalog(readMemoryByte, &reader, reader.length,
                                captureTemplate, &capture, count);
}

int main() {
    char canonical[64];
    assert(catalogCanonicalAssetName("58x60_standard (3).ZPL", canonical, sizeof(canonical)));
    assert(strcmp(canonical, "58x60_standard.ZPL") == 0);
    assert(catalogCanonicalAssetName("58x60_standard (12).png", canonical, sizeof(canonical)));
    assert(strcmp(canonical, "58x60_standard.png") == 0);
    assert(catalogCanonicalAssetName("label (draft).zpl", canonical, sizeof(canonical)));
    assert(strcmp(canonical, "label (draft).zpl") == 0);

    const char products[] = R"json([{"id":"p1","name":"Tea \"Green\"","composition":"leaf\n","pricePerKg":12.5,"productCode":"123456"}])json";
    ProductCapture pc{};
    uint8_t count = 0;
    assert(parseProducts(products, pc, count));
    assert(count == 1 && pc.calls == 1);
    assert(strcmp(pc.item.id, "p1") == 0);
    assert(strcmp(pc.item.name, "Tea \"Green\"") == 0);
    assert(strcmp(pc.item.composition, "leaf\n") == 0);
    assert(strcmp(pc.item.pricePerKg, "12.5") == 0);

    // Historical ScalePrinter product files may wrap the array in metadata.
    // Preserve the old loader's behavior: find and parse the nested products array.
    const char wrappedProducts[] =
        R"json({"database":"ScalePrinter","version":1,"description":"demo, {catalog}","products":[{"id":"p2","name":"Свинина домашня охолоджена","composition":"Борошно пшеничне, вода питна","pricePerKg":null,"productCode":"221234"}]})json";
    assert(parseProducts(wrappedProducts, pc, count));
    assert(count == 1 && pc.calls == 2);
    assert(strcmp(pc.item.id, "p2") == 0);
    assert(strcmp(pc.item.productCode, "221234") == 0);
    assert(pc.item.pricePerKg[0] == '\0');

    const char templates[] = R"json([{"id":"t1","name":"Label","description":"CAS","width":80,"height":36,"file":"label.zpl","preview":"label.png","manifest":"label.json"}])json";
    TemplateCapture tc{};
    assert(parseTemplates(templates, tc, count));
    assert(count == 1 && tc.calls == 1);
    assert(tc.item.width == 80 && tc.item.height == 36);
    assert(strcmp(tc.item.file, "label.zpl") == 0);
    assert(strcmp(tc.item.manifest, "label.json") == 0);

    // Match asset upload canonicalization: references in templates.json must
    // resolve whether the browser appended a duplicate suffix to the upload
    // filename or the catalog itself contains that suffix.
    const char duplicateAssetNames[] =
        R"json([{"id":"t_dup","name":"Label","width":80,"height":36,"file":"58x60_standard (3).ZPL","preview":"preview (2).png"}])json";
    assert(parseTemplates(duplicateAssetNames, tc, count));
    assert(strcmp(tc.item.file, "58x60_standard.ZPL") == 0);
    assert(strcmp(tc.item.preview, "preview.png") == 0);

    const char draftAssetNames[] =
        R"json([{"id":"t_draft","name":"Label","width":80,"height":36,"file":"label (draft).zpl","preview":"label (draft).png"}])json";
    assert(parseTemplates(draftAssetNames, tc, count));
    assert(strcmp(tc.item.file, "label (draft).zpl") == 0);
    assert(strcmp(tc.item.preview, "label (draft).png") == 0);

    const char utf8AssetNames[] =
        R"json([{"id":"t_utf8","name":"Етикетка","width":80,"height":36,"file":"Етикетка №1.zpl","preview":"Ескіз 1.png"}])json";
    assert(parseTemplates(utf8AssetNames, tc, count));
    assert(strcmp(tc.item.file, "Етикетка №1.zpl") == 0);
    assert(strcmp(tc.item.preview, "Ескіз 1.png") == 0);

    const char empty[] = " [ ] ";
    assert(parseProducts(empty, pc, count));
    assert(count == 0);

    // Product text must be retained in full up to the documented 511-byte
    // UTF-8 field limit; the UI must not silently clip imported values.
    char longProduct[5000];
    char* longCursor = longProduct;
    const char* longPrefix = R"json([{"id":"long","name":")json";
    memcpy(longCursor, longPrefix, strlen(longPrefix));
    longCursor += strlen(longPrefix);
    memset(longCursor, 'N', 400);
    longCursor += 400;
    const char* compositionKey = R"json(","composition":")json";
    memcpy(longCursor, compositionKey, strlen(compositionKey));
    longCursor += strlen(compositionKey);
    memset(longCursor, 'C', 1200);
    longCursor += 1200;
    const char* longSuffix = R"json(","productCode":"123456"}])json";
    memcpy(longCursor, longSuffix, strlen(longSuffix) + 1);
    assert(parseProducts(longProduct, pc, count));
    assert(strlen(pc.item.name) == 400);
    assert(strlen(pc.item.composition) == 1200);
    assert(pc.item.name[399] == 'N' && pc.item.composition[1199] == 'C');

    // Maximum name and composition must coexist in one catalog object.
    longCursor = longProduct;
    memcpy(longCursor, longPrefix, strlen(longPrefix));
    longCursor += strlen(longPrefix);
    memset(longCursor, 'N', 511);
    longCursor += 511;
    memcpy(longCursor, compositionKey, strlen(compositionKey));
    longCursor += strlen(compositionKey);
    memset(longCursor, 'C', 1535);
    longCursor += 1535;
    memcpy(longCursor, longSuffix, strlen(longSuffix) + 1);
    assert(parseProducts(longProduct, pc, count));
    assert(strlen(pc.item.name) == 511);
    assert(strlen(pc.item.composition) == 1535);
    assert(pc.item.name[510] == 'N' && pc.item.composition[1534] == 'C');

    char overLimit[5000];
    longCursor = overLimit;
    memcpy(longCursor, longPrefix, strlen(longPrefix));
    longCursor += strlen(longPrefix);
    memset(longCursor, 'N', 1536);
    longCursor += 1536;
    memcpy(longCursor, longSuffix, strlen(longSuffix) + 1);
    assert(!parseProducts(overLimit, pc, count));

    const char malformed[] = R"json([{"id":"p1")json";
    assert(!parseProducts(malformed, pc, count));

    const char missingArrayEnd[] =
        R"json([{"id":"p1","name":"Tea","productCode":"123456"})json";
    assert(!parseProducts(missingArrayEnd, pc, count));

    const char trailingGarbage[] =
        R"json([{"id":"p1","name":"Tea","productCode":"123456"}]x)json";
    assert(!parseProducts(trailingGarbage, pc, count));


    const char missingProductName[] =
        R"json([{"id":"p2","productCode":"654321"}])json";
    assert(!parseProducts(missingProductName, pc, count));

    const char missingProductCode[] =
        R"json([{"id":"p2","name":"Coffee"}])json";
    assert(!parseProducts(missingProductCode, pc, count));

    const char missingTemplateFile[] =
        R"json([{"id":"t2","name":"Label"}])json";
    assert(!parseTemplates(missingTemplateFile, tc, count));

    const char emptyRequiredField[] =
        R"json([{"id":"p2","name":"","productCode":"654321"}])json";
    assert(!parseProducts(emptyRequiredField, pc, count));
    const char invalidProductCode[] =
        R"json([{"id":"p3","name":"Tea","productCode":"12A456"}])json";
    assert(!parseProducts(invalidProductCode, pc, count));

    const char invalidPrice[] =
        R"json([{"id":"p3","name":"Tea","productCode":"123456","pricePerKg":"12x"}])json";
    assert(!parseProducts(invalidPrice, pc, count));

    const char invalidTemplatePath[] =
        R"json([{"id":"t3","name":"Label","width":80,"height":36,"file":"../evil.zpl"}])json";
    assert(!parseTemplates(invalidTemplatePath, tc, count));

    const char invalidTemplateSize[] =
        R"json([{"id":"t3","name":"Label","width":0,"height":36,"file":"label.zpl"}])json";
    assert(!parseTemplates(invalidTemplateSize, tc, count));

    const char invalidManifestPath[] =
        R"json([{"id":"t3","name":"Label","width":80,"height":36,"file":"label.zpl","manifest":"../evil.json"}])json";
    assert(!parseTemplates(invalidManifestPath, tc, count));

    const char invalidPreview[] =
        R"json([{"id":"t3","name":"Label","width":80,"height":36,"file":"label.zpl","preview":"payload.exe"}])json";
    assert(!parseTemplates(invalidPreview, tc, count));

    const char fractionalTemplateSize[] =
        R"json([{"id":"t4","name":"Label","width":80.5,"height":36,"file":"label.zpl"}])json";
    assert(!parseTemplates(fractionalTemplateSize, tc, count));

    const char spacedTemplateSize[] =
        R"json([ { "id" : "t5", "name" : "Label", "width" : 80 , "height" : 36 , "file" : "label.zpl" } ])json";
    assert(parseTemplates(spacedTemplateSize, tc, count));
    assert(tc.item.width == 80 && tc.item.height == 36);

    const char emptyTemplates[] = R"json([])json";
    assert(parseTemplates(emptyTemplates, tc, count));
    assert(count == 0);

    const char nestedProductId[] =
        R"json([{"metadata":{"id":"nested"},"name":"Tea","productCode":"123456"}])json";
    assert(!parseProducts(nestedProductId, pc, count));

    const char nestedTemplateFile[] =
        R"json([{"id":"t6","name":"Label","width":80,"height":36,"metadata":{"file":"label.zpl"}}])json";
    assert(!parseTemplates(nestedTemplateFile, tc, count));

    const char bracesInString[] =
        R"json([{"id":"p7","name":"Tea","composition":"mix {green} [leaf]","productCode":"123456"}])json";
    assert(parseProducts(bracesInString, pc, count));
    assert(strcmp(pc.item.composition, "mix {green} [leaf]") == 0);

    const char mismatchedObjectClose[] =
        R"json([{"id":"p8","name":"Tea","productCode":"123456"]])json";
    assert(!parseProducts(mismatchedObjectClose, pc, count));

    const char mismatchedNestedClose[] =
        R"json([{"id":"p9","name":"Tea","composition":[1},"productCode":"123456"}])json";
    assert(!parseProducts(mismatchedNestedClose, pc, count));


    // Wrapped catalogs may contain metadata after the data array as well.
    const char wrappedProductsWithTail[] =
        R"json({"products":[{"id":"p10","name":"Tea","productCode":"123456"}],"checksum":{"source":"legacy","items":[1,2,3]},"active":true})json";
    assert(parseProducts(wrappedProductsWithTail, pc, count));
    assert(count == 1 && strcmp(pc.item.id, "p10") == 0);

    const char wrappedTemplates[] =
        R"json({"database":"ScalePrinter","templates":[{"id":"t10","name":"Label","description":"CAS","width":80,"height":36,"file":"label.zpl","preview":"label.png"}],"revision":2})json";
    assert(parseTemplates(wrappedTemplates, tc, count));
    assert(count == 1 && strcmp(tc.item.id, "t10") == 0);

    const char wrappedTemplatesEmpty[] =
        R"json({"templates":[],"revision":2})json";
    assert(parseTemplates(wrappedTemplatesEmpty, tc, count));
    assert(count == 0);

    const char wrappedTrailingComma[] =
        R"json({"products":[{"id":"p11","name":"Tea","productCode":"123456"}],})json";
    assert(!parseProducts(wrappedTrailingComma, pc, count));

    const char wrappedMissingRootClose[] =
        R"json({"products":[{"id":"p12","name":"Tea","productCode":"123456"}])json";
    assert(!parseProducts(wrappedMissingRootClose, pc, count));

    const char wrappedTrailingGarbage[] =
        R"json({"products":[],"revision":2}x)json";
    assert(!parseProducts(wrappedTrailingGarbage, pc, count));

    return 0;
}
