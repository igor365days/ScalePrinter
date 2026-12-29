#include <assert.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <stdint.h>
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
    uint8_t firstChunk[512];size_t exportTotal=0,exportBytes=0;
    assert(scaleprinter::templateTarExportChunkById("portable_template",0,
        firstChunk,sizeof(firstChunk),exportTotal,exportBytes));
    assert(exportTotal==total&&exportBytes==512);
    assert(memcmp(firstChunk,"portable_template.zpl",21)==0);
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
