#include <assert.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <stdint.h>
#include <stdio.h>
#include <zlib.h>
#include <stddef.h>

static std::map<std::string, std::string> files;
static std::string activePath;
static std::string readBuffer;
static size_t readPosition = 0;
static bool writeMode = false;
static bool failOpenRead = false;
static bool failRemove = false;
static bool failProductInstallRename = false;
static bool failProductRestoreRename = false;
static bool failTemplateCatalogRename = false;

bool commonAppFilePathValid(const char* path);
bool commonAppFileOpenRead(const char* path, size_t& fileSize);
bool commonAppFileOpenWrite(const char* path);
int commonAppFileRead(uint8_t* destination, size_t capacity);
size_t commonAppFileWrite(const uint8_t* source, size_t length);
bool commonAppFileClose();
bool commonAppFileReadAt(const char* path, size_t offset,
                         uint8_t* destination, size_t capacity,
                         size_t& fileSize, size_t& bytesRead);
bool commonAppFileExists(const char* path);
bool commonAppFileRemove(const char* path);
bool commonAppFileRename(const char* from, const char* to);
bool commonAppFileSize(const char* path, size_t& fileSize);
bool commonAppFileCommitReplace(const char* temporaryPath, const char* targetPath);
bool commonAppFileClearDirectory(const char* path);
bool commonAppFileMakeDirectory(const char* path);
typedef bool (*CommonAppFileEntryPredicate)(const char*, bool, void*);
bool commonAppFileFindDirectoryEntry(const char* directoryPath,
    CommonAppFileEntryPredicate predicate, void* context,
    char* resultPath, size_t resultCapacity, bool& found);

#include "../../applications/scaleprinter/scaleprinter_catalog_repository.h"
#include "../../applications/scaleprinter/scaleprinter_upload_recovery.h"

bool commonAppFilePathValid(const char* path)
{
    if (path == nullptr || path[0] != '/' || path[1] == '\0') return false;
    for (size_t i = 0; path[i]; ++i) {
        const unsigned char c = static_cast<unsigned char>(path[i]);
        if (c < 0x20 || c == '\\' || c == ':' || i >= 63) return false;
    }
    return strstr(path, "..") == nullptr;
}

bool commonAppFileOpenRead(const char* path, size_t& fileSize)
{
    fileSize = 0;
    if (failOpenRead || !commonAppFilePathValid(path)) return false;
    const auto found = files.find(path);
    if (found == files.end()) return false;
    activePath = path;
    readBuffer = found->second;
    readPosition = 0;
    writeMode = false;
    fileSize = readBuffer.size();
    return true;
}

bool commonAppFileOpenWrite(const char* path)
{
    if (!commonAppFilePathValid(path)) return false;
    files[path] = "";
    activePath = path;
    readBuffer.clear();
    readPosition = 0;
    writeMode = true;
    return true;
}

int commonAppFileRead(uint8_t* destination, size_t capacity)
{
    if (writeMode || destination == nullptr || capacity == 0) return -1;
    const size_t count = std::min(capacity, readBuffer.size() - readPosition);
    if (count == 0) return 0;
    memcpy(destination, readBuffer.data() + readPosition, count);
    readPosition += count;
    return static_cast<int>(count);
}

size_t commonAppFileWrite(const uint8_t* source, size_t length)
{
    if (!writeMode || source == nullptr) return 0;
    files[activePath].append(reinterpret_cast<const char*>(source), length);
    return length;
}

bool commonAppFileClose()
{
    activePath.clear();
    readBuffer.clear();
    readPosition = 0;
    writeMode = false;
    return true;
}

bool commonAppFileReadAt(const char* path, size_t offset,
                         uint8_t* destination, size_t capacity,
                         size_t& fileSize, size_t& bytesRead)
{
    fileSize = 0;
    bytesRead = 0;
    if (!commonAppFilePathValid(path) || destination == nullptr) return false;
    const auto found = files.find(path);
    if (found == files.end()) return false;
    fileSize = found->second.size();
    if (offset > fileSize) return false;
    bytesRead = std::min(capacity, fileSize - offset);
    if (bytesRead) memcpy(destination, found->second.data() + offset, bytesRead);
    return true;
}

bool commonAppFileExists(const char* path)
{
    return commonAppFilePathValid(path) && files.find(path) != files.end();
}

bool commonAppFileRemove(const char* path)
{
    commonAppFileClose();
    if (!commonAppFilePathValid(path)) return false;
    if (failRemove && files.find(path) != files.end()) return false;
    files.erase(path);
    return true;
}

bool commonAppFileRename(const char* from, const char* to)
{
    commonAppFileClose();
    if (!commonAppFilePathValid(from) || !commonAppFilePathValid(to)) return false;
    if (failProductInstallRename && strcmp(from, "/products.tmp") == 0) return false;
    if (failProductRestoreRename && strcmp(from, "/products.bak") == 0) return false;
    if (failTemplateCatalogRename && strcmp(from, "/templates.tmp") == 0) return false;
    const auto found = files.find(from);
    if (found == files.end() || files.find(to) != files.end()) return false;
    files[to] = found->second;
    files.erase(found);
    return true;
}

bool commonAppFileSize(const char* path, size_t& fileSize)
{
    fileSize = 0;
    if (!commonAppFilePathValid(path)) return false;
    const auto found = files.find(path);
    if (found == files.end()) return false;
    fileSize = found->second.size();
    return true;
}

bool commonAppFileCommitReplace(const char* temporaryPath, const char* targetPath)
{
    if (!commonAppFilePathValid(temporaryPath) ||
        !commonAppFilePathValid(targetPath)) return false;
    files.erase(targetPath);
    return commonAppFileRename(temporaryPath, targetPath);
}

bool commonAppFileMakeDirectory(const char* path)
{
    return commonAppFilePathValid(path);
}


bool commonAppFileFindDirectoryEntry(const char* directoryPath,
    CommonAppFileEntryPredicate predicate, void* context,
    char* resultPath, size_t resultCapacity, bool& found)
{
    found = false;
    if (!commonAppFilePathValid(directoryPath) || predicate == nullptr ||
        resultPath == nullptr || resultCapacity == 0) return false;
    resultPath[0] = '\0';
    const std::string prefix = std::string(directoryPath) + "/";
    for (const auto& item : files) {
        if (item.first.compare(0, prefix.size(), prefix) != 0) continue;
        const char* entryPath = item.first.c_str();
        if (!predicate(entryPath, false, context)) continue;
        if (item.first.size() + 1 > resultCapacity) return false;
        memcpy(resultPath, entryPath, item.first.size() + 1);
        found = true;
        return true;
    }
    return true;
}

bool commonAppFileClearDirectory(const char* path)
{
    if (!commonAppFilePathValid(path)) return false;
    const std::string prefix = std::string(path) + "/";
    for (auto it = files.begin(); it != files.end();) {
        if (it->first.compare(0, prefix.size(), prefix) == 0)
            it = files.erase(it);
        else
            ++it;
    }
    return true;
}

static const char* flatCatalog =
    "["
    "{\"id\":\"keep\",\"name\":\"Keep\",\"description\":\"keep\",\"width\":80,\"height\":36,"
    "\"file\":\"shared.zpl\",\"preview\":\"shared.png\",\"extra\":{\"keep\":true}},"
    "{\"id\":\"delete\",\"name\":\"Delete\",\"description\":\"remove\",\"width\":58,\"height\":60,"
    "\"file\":\"shared.zpl\",\"preview\":\"delete.png\",\"extra\":\"preserve-before-delete\"}"
    "]";

static const char* wrappedCatalog =
    "{\"database\":\"ScalePrinter\",\"version\":4,"
    "\"templates\":["
    "{\"id\":\"keep\",\"name\":\"Keep\",\"width\":80,\"height\":36,"
    "\"file\":\"shared.zpl\",\"preview\":\"shared.png\",\"vendor\":{\"x\":1}},"
    "{\"id\":\"delete\",\"name\":\"Delete\",\"width\":58,\"height\":60,"
    "\"file\":\"delete.zpl\",\"preview\":\"delete.png\",\"custom\":[1,2,3]}"
    "],\"checksum\":{\"source\":\"legacy\"},\"active\":true}";

static void resetFiles(const char* catalog)
{
    files.clear();
    commonAppFileClose();
    failOpenRead = false;
    failRemove = false;
    failProductInstallRename = false;
    failProductRestoreRename = false;
    files["/templates.json"] = catalog;
    files["/templates/shared.zpl"] = "shared-zpl";
    files["/templates/shared.png"] = "shared-preview";
    files["/templates/delete.png"] = "delete-preview";
    files["/templates/delete.zpl"] = "delete-zpl";
    files["/selected_template.txt"] = "delete";
}

static const char* productCatalog =
    "["
    "{\"id\":\"p-001\",\"name\":\"Sausage A\",\"composition\":\"Meat 95%\","
    "\"pricePerKg\":\"373.50\",\"productCode\":\"021045\"},"
    "{\"id\":\"p-002\",\"name\":\"Sausage B\",\"composition\":\"Meat 90%\","
    "\"pricePerKg\":\"\",\"productCode\":\"200354\"}"
    "]";

static void testProductSelection()
{
    files.clear();
    commonAppFileClose();
    failOpenRead = false;
    files["/products.json"] = productCatalog;

    assert(scaleprinter::selectProductById("p-002"));
    const scaleprinter::ProductRecord* selected =
        scaleprinter::getSelectedProductRecord();
    assert(selected != nullptr);
    assert(strcmp(selected->id, "p-002") == 0);
    assert(strcmp(selected->name, "Sausage B") == 0);
    assert(strcmp(selected->composition, "Meat 90%") == 0);
    assert(strcmp(selected->productCode, "200354") == 0);
    assert(files["/selected_product.txt"] == "p-002");

    assert(!scaleprinter::selectProductById("missing"));
    assert(scaleprinter::getSelectedProductRecord() == nullptr);
    assert(files["/selected_product.txt"] == "p-002");
}

static void testInterruptedUploadRecovery()
{
    files.clear();
    commonAppFileClose();
    failOpenRead = false;
    failRemove = false;
    failProductInstallRename = false;
    failProductRestoreRename = false;
    files["/products.json"] = productCatalog;
    files["/templates.json"] = flatCatalog;
    const std::string oldProducts = files["/products.json"];
    const std::string oldTemplates = files["/templates.json"];
    files["/products.tmp"] = "partial-products";
    files["/templates.tmp"] = "partial-templates";
    files["/upload.tmp"] = "partial-asset";

    assert(scaleprinter::recoverInterruptedUploadFiles());
    assert(files["/products.json"] == oldProducts);
    assert(files["/templates.json"] == oldTemplates);
    assert(files.find("/products.tmp") == files.end());
    assert(files.find("/templates.tmp") == files.end());
    assert(files.find("/upload.tmp") == files.end());

    // Power loss after moving the old catalogs to backups must restore them.
    files.erase("/products.json");
    files.erase("/templates.json");
    files["/products.bak"] = oldProducts;
    files["/templates.bak"] = oldTemplates;
    files["/products.tmp"] = "uncommitted-products";
    files["/templates.tmp"] = "uncommitted-templates";
    assert(scaleprinter::recoverInterruptedUploadFiles());
    assert(files["/products.json"] == oldProducts);
    assert(files["/templates.json"] == oldTemplates);
    assert(files.find("/products.bak") == files.end());
    assert(files.find("/templates.bak") == files.end());
    assert(files.find("/products.tmp") == files.end());
    assert(files.find("/templates.tmp") == files.end());

    // If replacement completed before power loss, keep the new catalog and
    // discard the now-obsolete backup.
    files["/products.json"] = "new-valid-products";
    files["/templates.json"] = "new-valid-templates";
    files["/products.bak"] = oldProducts;
    files["/templates.bak"] = oldTemplates;
    assert(scaleprinter::recoverInterruptedUploadFiles());
    assert(files["/products.json"] == "new-valid-products");
    assert(files["/templates.json"] == "new-valid-templates");
    assert(files.find("/products.bak") == files.end());
    assert(files.find("/templates.bak") == files.end());

    // A cleanup failure is reported and leaves the committed catalog intact;
    // a later startup/retry can complete the cleanup.
    files["/products.tmp"] = "partial-products";
    failRemove = true;
    assert(!scaleprinter::recoverInterruptedUploadFiles());
    assert(files["/products.json"] == "new-valid-products");
    assert(files["/products.tmp"] == "partial-products");
    failRemove = false;
    assert(scaleprinter::recoverInterruptedUploadFiles());
    assert(files.find("/products.tmp") == files.end());
    assert(files["/products.json"] == "new-valid-products");
}

static void testCatalogCommitRollback()
{
    files.clear();
    commonAppFileClose();
    failRemove = false;
    failProductInstallRename = false;
    failProductRestoreRename = false;
    files["/products.json"] = "previous-valid-catalog";
    files["/products.tmp"] = "new-valid-catalog";
    bool rollbackFailed = false;
    bool backupCleanupFailed = false;

    assert(scaleprinter::commitCatalogImport(
        "/products.tmp", "/products.json", "/products.bak",
        rollbackFailed, backupCleanupFailed));
    assert(!rollbackFailed && !backupCleanupFailed);
    assert(files["/products.json"] == "new-valid-catalog");
    assert(files.find("/products.bak") == files.end());
    assert(files.find("/products.tmp") == files.end());

    // If installing the new catalog fails, the previous one is restored.
    files["/products.json"] = "previous-valid-catalog";
    files["/products.tmp"] = "new-valid-catalog";
    failProductInstallRename = true;
    assert(!scaleprinter::commitCatalogImport(
        "/products.tmp", "/products.json", "/products.bak",
        rollbackFailed, backupCleanupFailed));
    assert(!rollbackFailed);
    assert(files["/products.json"] == "previous-valid-catalog");
    assert(files.find("/products.bak") == files.end());
    failProductInstallRename = false;

    // If immediate rollback also fails, keep the backup and restore it on
    // the next startup; never delete the only valid catalog copy.
    files["/products.json"] = "previous-valid-catalog";
    files["/products.tmp"] = "new-valid-catalog";
    failProductInstallRename = true;
    failProductRestoreRename = true;
    assert(!scaleprinter::commitCatalogImport(
        "/products.tmp", "/products.json", "/products.bak",
        rollbackFailed, backupCleanupFailed));
    assert(rollbackFailed);
    assert(files.find("/products.json") == files.end());
    assert(files["/products.bak"] == "previous-valid-catalog");
    failProductInstallRename = false;
    failProductRestoreRename = false;
    assert(scaleprinter::recoverInterruptedUploadFiles());
    assert(files["/products.json"] == "previous-valid-catalog");
    assert(files.find("/products.bak") == files.end());

    // If the new target is installed but backup cleanup fails, the new target
    // remains valid and startup removes the obsolete backup.
    files["/products.json"] = "previous-valid-catalog";
    files["/products.tmp"] = "new-valid-catalog";
    failRemove = true;
    assert(scaleprinter::commitCatalogImport(
        "/products.tmp", "/products.json", "/products.bak",
        rollbackFailed, backupCleanupFailed));
    assert(backupCleanupFailed);
    assert(files["/products.json"] == "new-valid-catalog");
    assert(files["/products.bak"] == "previous-valid-catalog");
    failRemove = false;
    assert(scaleprinter::recoverInterruptedUploadFiles());
    assert(files["/products.json"] == "new-valid-catalog");
    assert(files.find("/products.bak") == files.end());
}

static void testAppendBe32(std::vector<uint8_t>& out,uint32_t value)
{
    out.push_back(static_cast<uint8_t>(value>>24));
    out.push_back(static_cast<uint8_t>(value>>16));
    out.push_back(static_cast<uint8_t>(value>>8));
    out.push_back(static_cast<uint8_t>(value));
}
static uint32_t testPngCrc(const uint8_t* data,size_t length)
{
    uint32_t crc=0xFFFFFFFFUL;
    for(size_t i=0;i<length;++i)crc=scaleprinter::templateTarCrcUpdate(crc,data[i]);
    return crc^0xFFFFFFFFUL;
}
static void testAppendPngChunk(std::vector<uint8_t>& png,const char* type,
                               const std::vector<uint8_t>& data)
{
    testAppendBe32(png,static_cast<uint32_t>(data.size()));
    const size_t start=png.size();png.insert(png.end(),type,type+4);
    png.insert(png.end(),data.begin(),data.end());
    testAppendBe32(png,testPngCrc(png.data()+start,png.size()-start));
}
static std::vector<uint8_t> testMakeValidPng()
{
    const uint32_t width=464,height=480;
    std::vector<uint8_t> png={137,80,78,71,13,10,26,10};
    std::vector<uint8_t> ihdr;testAppendBe32(ihdr,width);testAppendBe32(ihdr,height);
    ihdr.push_back(8);ihdr.push_back(6);ihdr.push_back(0);ihdr.push_back(0);ihdr.push_back(0);
    testAppendPngChunk(png,"IHDR",ihdr);
    std::vector<uint8_t> raw(static_cast<size_t>(height)*(1+static_cast<size_t>(width)*4),255);
    for(uint32_t y=0;y<height;++y)raw[static_cast<size_t>(y)*(1+static_cast<size_t>(width)*4)]=0;
    uLongf compressedLength=compressBound(static_cast<uLong>(raw.size()));
    std::vector<uint8_t> compressed(compressedLength);
    assert(compress2(compressed.data(),&compressedLength,raw.data(),
        static_cast<uLong>(raw.size()),Z_BEST_SPEED)==Z_OK);
    compressed.resize(compressedLength);testAppendPngChunk(png,"IDAT",compressed);
    testAppendPngChunk(png,"IEND",{});
    return png;
}
static void testTarOctal(uint8_t* field,size_t length,size_t value)
{
    char text[32];snprintf(text,sizeof(text),"%0*lo",static_cast<int>(length-1),
        static_cast<unsigned long>(value));
    memset(field,0,length);memcpy(field,text,length-1);field[length-1]=' ';
}
static std::vector<uint8_t> testTarHeader(const std::string& name,size_t size)
{
    std::vector<uint8_t> header(512,0);memcpy(header.data(),name.c_str(),name.size());
    testTarOctal(header.data()+100,8,0644);testTarOctal(header.data()+108,8,0);
    testTarOctal(header.data()+116,8,0);testTarOctal(header.data()+124,12,size);
    testTarOctal(header.data()+136,12,0);memset(header.data()+148,' ',8);
    header[156]='0';memcpy(header.data()+257,"ustar",5);header[262]=0;
    header[263]='0';header[264]='0';
    size_t sum=0;for(uint8_t byte:header)sum+=byte;
    char checksum[8];snprintf(checksum,sizeof(checksum),"%06lo",static_cast<unsigned long>(sum));
    memcpy(header.data()+148,checksum,6);header[154]=' ';header[155]=0;
    return header;
}
static void testTarAddFile(std::vector<uint8_t>& archive,const std::string& name,
                           const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> header=testTarHeader(name,data.size());
    archive.insert(archive.end(),header.begin(),header.end());
    archive.insert(archive.end(),data.begin(),data.end());
    while(archive.size()%512)archive.push_back(0);
}
static std::string testShaHex(const uint8_t* bytes,size_t length){
    scaleprinter::TemplateTarSha256 sha;scaleprinter::templateTarShaInit(sha);
    scaleprinter::templateTarShaUpdate(sha,bytes,length);
    uint8_t digest[32];scaleprinter::templateTarShaFinal(sha,digest);
    static const char hex[]="0123456789abcdef";std::string out;out.reserve(64);
    for(uint8_t value:digest){out.push_back(hex[value>>4]);out.push_back(hex[value&15]);}
    return out;
}
static void testReplaceDigest(std::string& json,const char* key,const std::string& value){
    const std::string marker=std::string("\"")+key+"\":\""+std::string(64,'0')+"\"";
    const size_t at=json.find(marker);assert(at!=std::string::npos);
    json.replace(at,marker.size(),std::string("\"")+key+"\":\""+value+"\"");
}
static std::vector<uint8_t> testMakeTemplateArchive()
{
    const std::string zpl=
        "^XA\n^PW464\n^LL480\n^CI33\n^DFE:PRODUCT_NAME.ZPL\n^TBN,444,60,0,0,0\n^FN1\n^XZ\n"
        "^XA\n^PW464\n^LL480\n^CI33\n^DFE:WORKING.ZPL\n^TBN,444,60,0,0,0\n"
        "^FN2\n^FN3\n^FN4\n^FN5\n^BEN,75,Y,N\n^FN6\n^XZ\n";
    const std::vector<uint8_t> png=testMakeValidPng();
    std::string json=R"json({
      "format":"label-template","package_format_version":1,"project_schema_version":1,
      "metadata":{"name":"58x60_standard","display_name":"Standard","description":"Install test"},
      "size":{"width_mm":58,"height_mm":60,"dpi":203,"width_dots":464,"height_dots":480},
      "fields":[
        {"id":"FN1","name":"Name","type":"text","required":true},
        {"id":"FN2","name":"Weight","type":"weight","required":true},
        {"id":"FN3","name":"Composition","type":"text","required":false},
        {"id":"FN4","name":"Price","type":"price","required":true},
        {"id":"FN5","name":"Sum","type":"sum","required":true},
        {"id":"FN6","name":"Barcode","type":"ean13","required":true}
      ],
      "editor":{"version":1,"encoding":"^CI33","sample_data":{},"selected_object_id":"fn1","objects":[
        {"id":"fn1","name":"Name","fn":"FN1","form":"PRODUCT_NAME","type":"text","x":0,"y":0,"w":444,"h":60,"font":20,"multiline":true},
        {"id":"fn2","name":"Weight","fn":"FN2","form":"WORKING","type":"text","x":0,"y":60,"w":200,"h":30,"font":20,"multiline":true},
        {"id":"fn3","name":"Composition","fn":"FN3","form":"WORKING","type":"text","x":0,"y":90,"w":444,"h":200,"font":20,"multiline":true},
        {"id":"fn4","name":"Price","fn":"FN4","form":"WORKING","type":"text","x":0,"y":300,"w":200,"h":30,"font":20,"multiline":true},
        {"id":"fn5","name":"Sum","fn":"FN5","form":"WORKING","type":"text","x":0,"y":330,"w":200,"h":30,"font":20,"multiline":true},
        {"id":"fn6","name":"Barcode","fn":"FN6","form":"WORKING","type":"barcode","x":220,"y":360,"w":200,"h":80,"module":2},
        {"id":"line1","name":"Rule","form":"WORKING","type":"line-h","x":0,"y":290,"w":444,"h":2,"thickness":2}
      ]},
      "integrity":{"algorithm":"sha256","zpl":"0000000000000000000000000000000000000000000000000000000000000000","png":"0000000000000000000000000000000000000000000000000000000000000000","json":"0000000000000000000000000000000000000000000000000000000000000000"}
    })json";
    testReplaceDigest(json,"zpl",testShaHex(reinterpret_cast<const uint8_t*>(zpl.data()),zpl.size()));
    testReplaceDigest(json,"png",testShaHex(png.data(),png.size()));
    testReplaceDigest(json,"json",testShaHex(reinterpret_cast<const uint8_t*>(json.data()),json.size()));
    std::vector<uint8_t> archive;
    testTarAddFile(archive,"58x60_standard.zpl",
        std::vector<uint8_t>(zpl.begin(),zpl.end()));
    testTarAddFile(archive,"58x60_standard.png",png);
    testTarAddFile(archive,"58x60_standard.json",
        std::vector<uint8_t>(json.begin(),json.end()));
    archive.resize(archive.size()+1024,0);
    return archive;
}
static bool testVectorRead(void* context,size_t offset,uint8_t* output,size_t length)
{
    const std::vector<uint8_t>* archive=static_cast<const std::vector<uint8_t>*>(context);
    if(archive==nullptr||offset>archive->size()||length>archive->size()-offset)return false;
    memcpy(output,archive->data()+offset,length);return true;
}

static void testTemplateTarInstallAndRollback()
{
    const std::vector<uint8_t> archive=testMakeTemplateArchive();
    resetFiles("[]");
    files["/template.tar.tmp"]=std::string(archive.begin(),archive.end());
    assert(scaleprinter::installTemplateTar("/template.tar.tmp"));
    assert(files.count("/template.tar.tmp")==0);
    assert(files.count("/templates/tpl00001.zpl")==1);
    assert(files.count("/templates/tpl00001.png")==1);
    assert(files.count("/templates/tpl00001.json")==1);
    assert(files["/templates.json"].find("\"id\":\"58x60_standard\"")!=std::string::npos);
    assert(files["/templates.json"].find("\"manifest\":\"tpl00001.json\"")!=std::string::npos);

    std::vector<uint8_t> exported;
    size_t total=0;
    for(size_t offset=0;offset<100000;){
        uint8_t chunk[512];size_t nextTotal=0,bytes=0;
        assert(scaleprinter::templateTarExportChunkById("58x60_standard",offset,
            chunk,sizeof(chunk),nextTotal,bytes));
        if(total==0)total=nextTotal;else assert(total==nextTotal);
        exported.insert(exported.end(),chunk,chunk+bytes);
        offset+=bytes;if(offset==total)break;
    }
    // Export must refuse a template whose stored preview was damaged
    // after installation; restore the byte before subsequent test steps.
    const std::string originalPng = files["/templates/tpl00001.png"];
    files["/templates/tpl00001.png"][32] ^= 0x01;
    uint8_t rejectedChunk[512]; size_t rejectedTotal=0,rejectedBytes=0;
    assert(!scaleprinter::templateTarExportChunkById("58x60_standard",0,
        rejectedChunk,sizeof(rejectedChunk),rejectedTotal,rejectedBytes));
    files["/templates/tpl00001.png"] = originalPng;

    scaleprinter::TemplateTarInfo exportedInfo={};
    assert(scaleprinter::templateTarValidate(testVectorRead,&exported,
        exported.size(),exportedInfo));
    assert(strcmp(exportedInfo.id,"58x60_standard")==0);

    files["/template.tar.tmp"]=std::string(archive.begin(),archive.end());
    assert(scaleprinter::installTemplateTar("/template.tar.tmp"));
    assert(files.count("/templates/tpl00001.zpl")==0);
    assert(files.count("/templates/tpl00001.png")==0);
    assert(files.count("/templates/tpl00001.json")==0);
    assert(files.count("/templates/tpl00002.zpl")==1);
    assert(files["/templates.json"].find("\"manifest\":\"tpl00002.json\"")!=std::string::npos);

    const std::string catalogBefore=files["/templates.json"];
    files["/template.tar.tmp"]=std::string(archive.begin(),archive.end());
    failTemplateCatalogRename=true;
    assert(!scaleprinter::installTemplateTar("/template.tar.tmp"));
    failTemplateCatalogRename=false;
    assert(files["/templates.json"]==catalogBefore);
    assert(files.count("/templates/tpl00002.zpl")==1);
    assert(files.count("/templates/tpl00001.zpl")==0);
    assert(files.count("/template-install.jrn")==0);
}

static void testTemplateTarExportChunks()
{
    resetFiles("[]");
    files["/templates/tpl00001.zpl"] = "ZPLDATA";
    files["/templates/tpl00001.png"] = "PNGDATA";
    files["/templates/tpl00001.json"] = "{\"format\":\"label-template\"}";
    scaleprinter::TemplateRecord record = {};
    strcpy(record.id, "portable_template");
    strcpy(record.file, "tpl00001.zpl");
    strcpy(record.preview, "tpl00001.png");
    strcpy(record.manifest, "tpl00001.json");
    std::vector<uint8_t> archive;
    size_t total = 0;
    for(size_t offset=0;offset<10000;){
        uint8_t chunk[512];size_t nextTotal=0,bytes=0;
        assert(scaleprinter::templateTarBuildExportChunk(record,offset,chunk,sizeof(chunk),nextTotal,bytes));
        if(total==0)total=nextTotal;else assert(total==nextTotal);
        archive.insert(archive.end(),chunk,chunk+bytes);
        offset+=bytes;
        if(offset==total)break;
    }
    assert(archive.size()==total);
    assert(memcmp(archive.data(),"portable_template.zpl",21)==0);
    assert(memcmp(archive.data()+257,"ustar",5)==0);
    char headerName[64]={};size_t headerSize=0;
    assert(scaleprinter::templateTarValidateHeader(archive.data(),headerName,sizeof(headerName),headerSize));
    assert(strcmp(headerName,"portable_template.zpl")==0&&headerSize==7);
    assert(std::string(archive.begin()+512,archive.begin()+519)=="ZPLDATA");
    // The PNG header starts after the first 512-byte data block.
    const size_t pngHeader=1024;
    assert(memcmp(archive.data()+pngHeader,"portable_template.png",21)==0);
    assert(memcmp(archive.data()+pngHeader+257,"ustar",5)==0);
    files["/templates.json"] =
        R"json([{"id":"portable_template","name":"Portable","description":"","width":58,"height":60,"file":"tpl00001.zpl","preview":"tpl00001.png","manifest":"tpl00001.json"}])json";
    // The lightweight fixture above is intentionally not a valid TAR V1
    // asset set. The ID-based export path must reject it rather than exporting
    // files that merely exist and have plausible sizes.
    uint8_t firstChunk[512];size_t exportTotal=0,exportBytes=0;
    assert(!scaleprinter::templateTarExportChunkById("portable_template",0,
        firstChunk,sizeof(firstChunk),exportTotal,exportBytes));
}

static void testTemplateDeleteCommitFaults()
{
    resetFiles(flatCatalog);
    const std::string catalogBefore = files["/templates.json"];
    const std::string sharedBefore = files["/templates/shared.zpl"];
    const std::string deleteBefore = files["/templates/delete.png"];

    // Failure to activate the replacement catalog must restore the old
    // registry and leave every old asset available.
    failTemplateCatalogRename = true;
    assert(!scaleprinter::deleteTemplateById("delete"));
    failTemplateCatalogRename = false;
    assert(files["/templates.json"] == catalogBefore);
    assert(files["/templates/shared.zpl"] == sharedBefore);
    assert(files["/templates/delete.png"] == deleteBefore);
    assert(files.count("/templates/delete.zpl") == 1);
    assert(files.count("/templates.tmp") == 0);
    assert(files.count("/templates.bak") == 0);

    // Once the registry commit succeeds, an asset-removal failure may leave
    // an orphan, but must never restore a reference to a deleted record.
    failRemove = true;
    assert(scaleprinter::deleteTemplateById("delete"));
    failRemove = false;
    assert(files["/templates.json"].find(R"json("id":"delete")json") == std::string::npos);
    assert(files.count("/templates/shared.zpl") == 1);
    assert(files.count("/templates/delete.png") == 1);
    assert(scaleprinter::cleanupUnreferencedTemplateAssets());
    assert(files.count("/templates/delete.png") == 0);
}

static void testTemplateReplacementRecoveryBoundaries()
{
    const std::vector<uint8_t> archive = testMakeTemplateArchive();
    resetFiles("[]");
    files["/template.tar.tmp"] = std::string(archive.begin(), archive.end());
    assert(scaleprinter::installTemplateTar("/template.tar.tmp"));
    const std::string oldCatalog = files["/templates.json"];
    assert(files.count("/templates/tpl00001.zpl") == 1);

    // Power loss after the journal and new assets are written, but before the
    // catalog commit: startup must discard the unreferenced new set and keep
    // the old complete set.
    files["/template-install.jrn"] = "tpl00002";
    files["/templates/tpl00002.zpl"] = "new-zpl";
    files["/templates/tpl00002.png"] = "new-png";
    files["/templates/tpl00002.json"] = "new-json";
    assert(scaleprinter::recoverInterruptedTemplateInstall());
    assert(files["/templates.json"] == oldCatalog);
    assert(files.count("/templates/tpl00001.zpl") == 1);
    assert(files.count("/templates/tpl00001.png") == 1);
    assert(files.count("/templates/tpl00001.json") == 1);
    assert(files.count("/templates/tpl00002.zpl") == 0);
    assert(files.count("/templates/tpl00002.png") == 0);
    assert(files.count("/templates/tpl00002.json") == 0);

    // Power loss after the new catalog commit: recovery must retain the new
    // referenced set and journal cleanup must not remove it.
    files["/templates.json"] =
        R"json([{"id":"58x60_standard","name":"Standard","description":"Install test","width":58,"height":60,"file":"tpl00002.zpl","preview":"tpl00002.png","manifest":"tpl00002.json"}])json";
    files["/template-install.jrn"] = "tpl00002";
    files["/templates/tpl00002.zpl"] = "new-zpl";
    files["/templates/tpl00002.png"] = "new-png";
    files["/templates/tpl00002.json"] = "new-json";
    assert(scaleprinter::recoverInterruptedTemplateInstall());
    assert(files.count("/templates/tpl00002.zpl") == 1);
    assert(files.count("/templates/tpl00002.png") == 1);
    assert(files.count("/templates/tpl00002.json") == 1);
    assert(files.count("/template-install.jrn") == 0);
    // The superseded set is now merely orphaned and is removed only by the
    // explicit cleanup operation, never by startup recovery.
    assert(files.count("/templates/tpl00001.zpl") == 1);
    assert(scaleprinter::cleanupUnreferencedTemplateAssets());
    assert(files.count("/templates/tpl00001.zpl") == 0);
    assert(files.count("/templates/tpl00002.zpl") == 1);
}

static void testCleanupInvalidRegisteredTemplates()
{
    const std::vector<uint8_t> archive = testMakeTemplateArchive();
    resetFiles("[]");
    files["/template.tar.tmp"] = std::string(archive.begin(), archive.end());
    assert(scaleprinter::installTemplateTar("/template.tar.tmp"));

    // Add a structurally valid registry entry whose three stored assets are
    // incomplete. Cleanup must commit its removal before deleting those files.
    std::string catalog = files["/templates.json"];
    assert(!catalog.empty() && catalog.back() == ']');
    catalog.pop_back();
    catalog += R"json(,{"id":"damaged","name":"Damaged","description":"","width":58,"height":60,"file":"bad.zpl","preview":"bad.png","manifest":"bad.json"}])json";
    files["/templates.json"] = catalog;
    files["/templates/bad.zpl"] = "broken-zpl";
    files["/templates/bad.png"] = "broken-png";
    files["/templates/bad.json"] = "broken-json";

    const std::string before = files["/templates.json"];
    failTemplateCatalogRename = true;
    assert(!scaleprinter::cleanupInvalidRegisteredTemplates());
    failTemplateCatalogRename = false;
    assert(files["/templates.json"] == before);
    assert(files.count("/templates/bad.zpl") == 1);
    assert(files.count("/templates/tpl00001.zpl") == 1);

    assert(scaleprinter::cleanupInvalidRegisteredTemplates());
    assert(files["/templates.json"].find("\"id\":\"damaged\"") == std::string::npos);
    assert(files.count("/templates/bad.zpl") == 0);
    assert(files.count("/templates/bad.png") == 0);
    assert(files.count("/templates/bad.json") == 0);
    assert(files.count("/templates/tpl00001.zpl") == 1);
    assert(files.count("/templates/tpl00001.png") == 1);
    assert(files.count("/templates/tpl00001.json") == 1);
}

static void testInterruptedTemplateInstallRecovery()
{
    const char* committedCatalog =
        R"json([{"id":"tpl","name":"Template","description":"","width":58,"height":60,"file":"tpl00001.zpl","preview":"tpl00001.png","manifest":"tpl00001.json"}])json";
    resetFiles(committedCatalog);
    files["/template-install.jrn"]="tpl00001";
    files["/templates/tpl00001.zpl"]="zpl";
    files["/templates/tpl00001.png"]="png";
    files["/templates/tpl00001.json"]="json";
    files["/template-zpl.new"]="staged";
    assert(scaleprinter::recoverInterruptedTemplateInstall());
    assert(files.count("/templates/tpl00001.zpl")==1);
    assert(files.count("/templates/tpl00001.png")==1);
    assert(files.count("/templates/tpl00001.json")==1);
    assert(files.count("/template-install.jrn")==0);
    assert(files.count("/template-zpl.new")==0);

    resetFiles("[]");
    files["/template-install.jrn"]="tpl00002";
    files["/templates/tpl00002.zpl"]="zpl";
    files["/templates/tpl00002.png"]="png";
    files["/templates/tpl00002.json"]="json";
    assert(scaleprinter::recoverInterruptedTemplateInstall());
    assert(files.count("/templates/tpl00002.zpl")==0);
    assert(files.count("/templates/tpl00002.png")==0);
    assert(files.count("/templates/tpl00002.json")==0);
    assert(files.count("/template-install.jrn")==0);
}

static void testTemplateCatalogUpsert()
{
    resetFiles(wrappedCatalog);
    scaleprinter::TemplateRecord record = {};
    strcpy(record.id, "delete");
    strcpy(record.name, "Updated label");
    strcpy(record.description, "TAR V1");
    record.width = 58;
    record.height = 60;
    strcpy(record.file, "tpl00001.zpl");
    strcpy(record.preview, "tpl00001.png");
    strcpy(record.manifest, "tpl00001.json");
    scaleprinter::TemplateRecord previous = {};
    bool existed = false;
    assert(scaleprinter::upsertTemplateRecord(record, previous, existed));
    assert(existed);
    assert(strcmp(previous.file, "delete.zpl") == 0);
    assert(strcmp(previous.preview, "delete.png") == 0);
    assert(previous.manifest[0] == '\0');
    const std::string& catalog = files["/templates.json"];
    assert(catalog.find("\"database\":\"ScalePrinter\"") != std::string::npos);
    assert(catalog.find("\"checksum\":{\"source\":\"legacy\"}") != std::string::npos);
    assert(catalog.find("\"vendor\":{\"x\":1}") != std::string::npos);
    assert(catalog.find("\"custom\":[1,2,3]") == std::string::npos);
    assert(catalog.find("\"manifest\":\"tpl00001.json\"") != std::string::npos);
    scaleprinter::TemplateRecord loaded = {};
    assert(scaleprinter::loadTemplateAtIndex(1, loaded));
    assert(strcmp(loaded.id, "delete") == 0);
    assert(strcmp(loaded.name, "Updated label") == 0);
    assert(strcmp(loaded.manifest, "tpl00001.json") == 0);
    assert(loaded.width == 58 && loaded.height == 60);
}

int main()
{
    testProductSelection();
    testInterruptedUploadRecovery();
    testCatalogCommitRollback();
    testTemplateCatalogUpsert();
    testTemplateTarExportChunks();
    testInterruptedTemplateInstallRecovery();
    testTemplateTarInstallAndRollback();
    testCleanupInvalidRegisteredTemplates();
    testTemplateDeleteCommitFaults();
    testTemplateReplacementRecoveryBoundaries();

    resetFiles(flatCatalog);
    files["/templates/orphan.tmp"] = "orphan";
    assert(scaleprinter::cleanupUnreferencedTemplateAssets());
    assert(files.find("/templates/orphan.tmp") == files.end());
    assert(files.find("/templates/shared.zpl") != files.end());
    assert(files.find("/templates/delete.png") != files.end());
    files["/templates/orphan.tmp"] = "orphan";
    files["/templates.json"] = "invalid catalog";
    assert(!scaleprinter::cleanupUnreferencedTemplateAssets());
    assert(files.find("/templates/orphan.tmp") != files.end());

    resetFiles(flatCatalog);
    assert(scaleprinter::deleteTemplateById("delete"));
    assert(files.find("/selected_template.txt") == files.end());
    assert(files.find("/templates/shared.zpl") != files.end());
    assert(files.find("/templates/shared.png") != files.end());
    assert(files.find("/templates/delete.png") == files.end());
    // delete.zpl is an unrelated orphan in this fixture and must not be touched.
    assert(files.find("/templates/delete.zpl") != files.end());
    assert(files["/templates.json"].find("\"extra\":{\"keep\":true}") != std::string::npos);
    assert(files["/templates.json"].find("\"id\":\"delete\"") == std::string::npos);
    assert(scaleprinter::loadSelectedTemplateCatalog() == true);
    assert(scaleprinter::getTemplateCatalogCount() == 1);
    assert(scaleprinter::getSelectedTemplateRecord() == nullptr);

    resetFiles(wrappedCatalog);
    assert(scaleprinter::deleteTemplateById("delete"));
    const std::string& wrapped = files["/templates.json"];
    assert(wrapped.find("\"database\":\"ScalePrinter\"") != std::string::npos);
    assert(wrapped.find("\"version\":4") != std::string::npos);
    assert(wrapped.find("\"checksum\":{\"source\":\"legacy\"}") != std::string::npos);
    assert(wrapped.find("\"active\":true") != std::string::npos);
    assert(wrapped.find("\"vendor\":{\"x\":1}") != std::string::npos);
    assert(wrapped.find("\"custom\":[1,2,3]") == std::string::npos);
    assert(wrapped.find("\"id\":\"delete\"") == std::string::npos);
    assert(files.find("/templates/shared.zpl") != files.end());
    assert(files.find("/templates/delete.zpl") == files.end());

    resetFiles(flatCatalog);
    const std::string before = files["/templates.json"];
    assert(!scaleprinter::deleteTemplateById("missing"));
    assert(files["/templates.json"] == before);
    assert(files.find("/templates/delete.zpl") != files.end());

    resetFiles(flatCatalog);
    failOpenRead = true;
    assert(scaleprinter::templateAssetReferenced("shared.zpl"));
    failOpenRead = false;

    resetFiles(wrappedCatalog);
    assert(scaleprinter::clearTemplateStorage());
    const std::string& cleared = files["/templates.json"];
    assert(cleared.find("\"database\":\"ScalePrinter\"") != std::string::npos);
    assert(cleared.find("\"version\":4") != std::string::npos);
    assert(cleared.find("\"templates\":[]") != std::string::npos);
    assert(files.find("/selected_template.txt") == files.end());
    assert(files.find("/templates/shared.zpl") == files.end());
    assert(files.find("/templates/delete.zpl") == files.end());
    assert(scaleprinter::loadSelectedTemplateCatalog());
    assert(scaleprinter::getTemplateCatalogCount() == 0);
    assert(scaleprinter::getSelectedTemplateRecord() == nullptr);

    resetFiles(wrappedCatalog);
    files.erase("/templates.json");
    assert(scaleprinter::clearTemplateStorage());
    assert(files["/templates.json"] == "[]");
    assert(files.find("/selected_template.txt") == files.end());
    assert(files.find("/templates/delete.png") == files.end());
    assert(files.find("/templates/shared.zpl") == files.end());

    return 0;
}
