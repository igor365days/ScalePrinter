#pragma once

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "scaleprinter_catalog_repository.h"
#include "scaleprinter_template_tar.h"
#include "scaleprinter_template_tar_validation.h"

namespace scaleprinter {

static const char TEMPLATE_TAR_UPLOAD_PATH[] = "/template.tar.tmp";
static const char TEMPLATE_TAR_STAGE_ZPL[] = "/template-zpl.new";
static const char TEMPLATE_TAR_STAGE_PNG[] = "/template-png.new";
static const char TEMPLATE_TAR_STAGE_JSON[] = "/template-json.new";
static const char TEMPLATE_TAR_JOURNAL_PATH[] = "/template-install.jrn";
static const char TEMPLATE_TAR_JOURNAL_TEMP_PATH[] = "/template-install.jrn.tmp";

inline bool templateTarReadFileAt(void* context,size_t offset,uint8_t* output,size_t length)
{
    const char* path=static_cast<const char*>(context);
    size_t fileSize=0,bytesRead=0;
    return path!=nullptr&&commonAppFileReadAt(path,offset,output,length,fileSize,bytesRead)&&
           bytesRead==length&&offset<=fileSize&&length<=fileSize-offset;
}

inline bool templateTarCopyMember(const char* archivePath,
                                  const TemplateTarMember& member,
                                  const char* destination)
{
    if(!commonAppFileRemove(destination)||!commonAppFileOpenWrite(destination))return false;
    size_t offset=0;
    while(offset<member.size){
        const size_t count=(member.size-offset)<sizeof(templateTarIoBuffer)
            ?member.size-offset:sizeof(templateTarIoBuffer);
        if(!templateTarReadFileAt(const_cast<char*>(archivePath),
             member.dataOffset+offset,templateTarIoBuffer,count)||
           commonAppFileWrite(templateTarIoBuffer,count)!=count){
            commonAppFileClose();commonAppFileRemove(destination);return false;
        }
        offset+=count;
    }
    if(!commonAppFileClose()){commonAppFileRemove(destination);return false;}
    size_t actual=0;
    return commonAppFileSize(destination,actual)&&actual==member.size;
}

inline bool templateTarWriteJournal(const char* base)
{
    if(base==nullptr||strncmp(base,"tpl",3)!=0||strlen(base)!=8)return false;
    if(!commonAppFileRemove(TEMPLATE_TAR_JOURNAL_TEMP_PATH)||
       !commonAppFileOpenWrite(TEMPLATE_TAR_JOURNAL_TEMP_PATH))return false;
    const size_t length=strlen(base);
    const bool written=commonAppFileWrite(
        reinterpret_cast<const uint8_t*>(base),length)==length;
    const bool closed=commonAppFileClose();
    if(!written||!closed){commonAppFileRemove(TEMPLATE_TAR_JOURNAL_TEMP_PATH);return false;}
    if(!commonAppFileRemove(TEMPLATE_TAR_JOURNAL_PATH)||
       !commonAppFileRename(TEMPLATE_TAR_JOURNAL_TEMP_PATH,TEMPLATE_TAR_JOURNAL_PATH)){
        commonAppFileRemove(TEMPLATE_TAR_JOURNAL_TEMP_PATH);return false;
    }
    return true;
}

inline bool templateTarAllocateAssetBase(char* base,size_t capacity)
{
    if(base==nullptr||capacity<9)return false;
    for(uint32_t index=1;index<=99999;++index){
        const int length=snprintf(base,capacity,"tpl%05lu",static_cast<unsigned long>(index));
        if(length!=8)return false;
        char path[32];
        snprintf(path,sizeof(path),"/templates/%s.zpl",base);
        if(commonAppFileExists(path))continue;
        snprintf(path,sizeof(path),"/templates/%s.png",base);
        if(commonAppFileExists(path))continue;
        snprintf(path,sizeof(path),"/templates/%s.json",base);
        if(commonAppFileExists(path))continue;
        return true;
    }
    return false;
}

inline bool templateTarRemoveAssetSet(const char* base)
{
    if(base==nullptr||strlen(base)!=8||strncmp(base,"tpl",3)!=0)return false;
    char path[40];bool ok=true;
    const char* extensions[3]={".zpl",".png",".json"};
    for(uint8_t i=0;i<3;++i){
        const int length=snprintf(path,sizeof(path),"/templates/%s%s",base,extensions[i]);
        if(length<=0||static_cast<size_t>(length)>=sizeof(path))return false;
        if(!commonAppFileRemove(path))ok=false;
    }
    return ok;
}

inline bool templateTarReadJournal(char* base,size_t capacity)
{
    size_t length=0;
    if(!commonAppFileOpenRead(TEMPLATE_TAR_JOURNAL_PATH,length))return false;
    commonAppFileClose();
    if(length!=8||capacity<9)return false;
    size_t actual=0,bytesRead=0;
    if(!commonAppFileReadAt(TEMPLATE_TAR_JOURNAL_PATH,0,
        reinterpret_cast<uint8_t*>(base),8,actual,bytesRead)||actual!=8||bytesRead!=8)
        return false;
    base[8]='\0';
    if(strncmp(base,"tpl",3)!=0)return false;
    for(uint8_t i=3;i<8;++i)if(base[i]<'0'||base[i]>'9')return false;
    return true;
}

inline bool recoverInterruptedTemplateInstall()
{
    (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_ZPL);
    (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_PNG);
    (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_JSON);
    if(!commonAppFileExists(TEMPLATE_TAR_JOURNAL_PATH)){
        (void)commonAppFileRemove(TEMPLATE_TAR_JOURNAL_TEMP_PATH);
        return true;
    }
    char base[9]={};
    if(!templateTarReadJournal(base,sizeof(base)))return false;
    const bool catalogExists=commonAppFileExists(TEMPLATE_CATALOG_PATH);
    if(catalogExists&&!validateTemplateCatalogFile(TEMPLATE_CATALOG_PATH))
        return false;
    char zpl[64],png[64],json[64];
    snprintf(zpl,sizeof(zpl),"%s.zpl",base);
    snprintf(png,sizeof(png),"%s.png",base);
    snprintf(json,sizeof(json),"%s.json",base);
    const bool committed=catalogExists&&templateAssetReferenced(zpl)&&
                         templateAssetReferenced(png)&&
                         templateAssetReferenced(json);
    if(!committed&&!templateTarRemoveAssetSet(base))return false;
    return commonAppFileRemove(TEMPLATE_TAR_JOURNAL_PATH);
}

inline bool templateTarRemovePreviousAssets(const TemplateRecord& previous)
{
    const char* names[3]={previous.file,previous.preview,previous.manifest};
    bool ok=true;
    for(uint8_t i=0;i<3;++i){
        if(names[i][0]=='\0')continue;
        bool duplicate=false;
        for(uint8_t j=0;j<i;++j)if(strcmp(names[i],names[j])==0)duplicate=true;
        if(duplicate||templateAssetReferenced(names[i]))continue;
        char path[80];
        const int length=snprintf(path,sizeof(path),"/templates/%s",names[i]);
        if(length<=0||static_cast<size_t>(length)>=sizeof(path)||
           !commonAppFileRemove(path))ok=false;
    }
    return ok;
}

struct TemplateCleanupLookup {
    bool catalogValidated;
};

inline bool templateCleanupCandidate(const char* entryPath,
                                     bool isDirectory,
                                     void* context)
{
    TemplateCleanupLookup* lookup =
        static_cast<TemplateCleanupLookup*>(context);
    if (lookup == nullptr || !lookup->catalogValidated || isDirectory ||
        entryPath == nullptr) return false;
    static const char prefix[] = "/templates/";
    if (strncmp(entryPath, prefix, sizeof(prefix) - 1) != 0) return false;
    const char* filename = entryPath + sizeof(prefix) - 1;
    if (filename[0] == '\0' || strchr(filename, '/') != nullptr) return false;
    // A valid catalog is the authority. If parsing fails while checking a
    // reference, templateAssetReferenced() fails closed and retains the file.
    return !templateAssetReferenced(filename);
}

// Explicit, selective cleanup. Never runs at boot and never removes a file
// referenced by a readable, structurally valid template catalog.
inline bool cleanupUnreferencedTemplateAssets()
{
    if (!commonAppFileExists(TEMPLATE_CATALOG_PATH) ||
        !validateTemplateCatalogFile(TEMPLATE_CATALOG_PATH) ||
        !commonAppFileMakeDirectory("/templates")) return false;
    TemplateCleanupLookup lookup = {true};
    while (true) {
        char candidate[64] = {};
        bool found = false;
        if (!commonAppFileFindDirectoryEntry(
                "/templates", templateCleanupCandidate, &lookup,
                candidate, sizeof(candidate), found)) return false;
        if (!found) return true;
        if (!commonAppFileRemove(candidate)) return false;
    }
}


struct TemplateStartupValidation {
    uint8_t checked;
    uint8_t invalid;
};

inline bool validateTemplateRecordAtStartup(const TemplateRecord& record,
                                            void* context)
{
    TemplateStartupValidation* result =
        static_cast<TemplateStartupValidation*>(context);
    if (result == nullptr) return false;
    if (result->checked < CATALOG_MAX_TEMPLATES) ++result->checked;
    if (!validateStoredTemplateAssets(record) &&
        result->invalid < CATALOG_MAX_TEMPLATES) ++result->invalid;
    return true;
}

// Find one registered record whose complete TAR V1 asset set is invalid.
// The scan is read-only; deletion is performed separately through the catalog's
// registry-first transaction, then the scan restarts against the new registry.
struct InvalidTemplateLookup {
    char id[SELECTION_ID_CAPACITY];
    bool found;
};

inline bool captureFirstInvalidTemplate(const TemplateRecord& record, void* context)
{
    InvalidTemplateLookup* lookup = static_cast<InvalidTemplateLookup*>(context);
    if (lookup == nullptr) return false;
    if (!validateStoredTemplateAssets(record)) {
        memcpy(lookup->id, record.id, strlen(record.id) + 1);
        lookup->found = true;
        return false;
    }
    return true;
}

inline bool findFirstInvalidRegisteredTemplate(InvalidTemplateLookup& lookup)
{
    lookup = {};
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(readCatalogByte, &reader, fileLength,
        captureFirstInvalidTemplate, &lookup, count);
    commonAppFileClose();
    return (parsed || lookup.found) && !reader.failed;
}

// Explicit cleanup only. Each damaged record is removed from the committed
// registry before deleteTemplateById removes its now-unreferenced assets.
// Re-scan after each commit: this avoids a second catalog model or an ID array.
inline bool cleanupInvalidRegisteredTemplates()
{
    if (!commonAppFileExists(TEMPLATE_CATALOG_PATH) ||
        !validateTemplateCatalogFile(TEMPLATE_CATALOG_PATH)) return false;
    for (uint8_t removed = 0; removed < CATALOG_MAX_TEMPLATES; ++removed) {
        InvalidTemplateLookup lookup = {};
        if (!findFirstInvalidRegisteredTemplate(lookup)) return false;
        if (!lookup.found) return true;
        if (!deleteTemplateById(lookup.id)) return false;
    }
    InvalidTemplateLookup remaining = {};
    return findFirstInvalidRegisteredTemplate(remaining) && !remaining.found;
}

// One bounded, read-only pass at boot. Invalid records are isolated; the
// registry and stored member bytes are never repaired or removed here.
inline bool validateTemplateAssetsAtStartup()
{
    TemplateStartupValidation result = {};
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) {
        return !commonAppFileExists(TEMPLATE_CATALOG_PATH);
    }
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(
        readCatalogByte, &reader, fileLength,
        validateTemplateRecordAtStartup, &result, count);
    commonAppFileClose();
    if (!parsed || reader.failed) return false;
    return true;
}

inline bool installTemplateTar(const char* archivePath)
{
    if(archivePath==nullptr||!recoverInterruptedTemplateInstall()||
       !recoverTemplateCatalogBackup()||!commonAppFileMakeDirectory("/templates"))return false;
    size_t archiveSize=0;
    if(!commonAppFileSize(archivePath,archiveSize))return false;
    TemplateTarInfo info={};
    if(!templateTarValidate(templateTarReadFileAt,
        const_cast<char*>(archivePath),archiveSize,info))return false;

    // The uploaded TAR already occupies flash. Ensure the three extracted
    // members plus bounded filesystem metadata headroom fit before staging.
    size_t freeBytes = 0;
    const size_t extractedBytes = info.zpl.size + info.png.size + info.json.size;
    static const size_t TEMPLATE_INSTALL_STORAGE_MARGIN = 4096;
    if (!commonAppFileFreeBytes(freeBytes) ||
        extractedBytes > freeBytes ||
        TEMPLATE_INSTALL_STORAGE_MARGIN > freeBytes - extractedBytes)
        return false;

    if(!templateTarCopyMember(archivePath,info.zpl,TEMPLATE_TAR_STAGE_ZPL)||
       !templateTarCopyMember(archivePath,info.png,TEMPLATE_TAR_STAGE_PNG)||
       !templateTarCopyMember(archivePath,info.json,TEMPLATE_TAR_STAGE_JSON)){
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_ZPL);
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_PNG);
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_JSON);
        return false;
    }

    char base[9]={};
    if(!templateTarAllocateAssetBase(base,sizeof(base))||
       !templateTarWriteJournal(base)){
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_ZPL);
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_PNG);
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_JSON);
        return false;
    }

    char zplName[64],pngName[64],jsonName[64];
    char zplPath[80],pngPath[80],jsonPath[80];
    snprintf(zplName,sizeof(zplName),"%s.zpl",base);
    snprintf(pngName,sizeof(pngName),"%s.png",base);
    snprintf(jsonName,sizeof(jsonName),"%s.json",base);
    snprintf(zplPath,sizeof(zplPath),"/templates/%s",zplName);
    snprintf(pngPath,sizeof(pngPath),"/templates/%s",pngName);
    snprintf(jsonPath,sizeof(jsonPath),"/templates/%s",jsonName);

    bool moved=commonAppFileRename(TEMPLATE_TAR_STAGE_ZPL,zplPath)&&
               commonAppFileRename(TEMPLATE_TAR_STAGE_PNG,pngPath)&&
               commonAppFileRename(TEMPLATE_TAR_STAGE_JSON,jsonPath);
    if(!moved){
        (void)templateTarRemoveAssetSet(base);
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_ZPL);
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_PNG);
        (void)commonAppFileRemove(TEMPLATE_TAR_STAGE_JSON);
        (void)commonAppFileRemove(TEMPLATE_TAR_JOURNAL_PATH);
        return false;
    }

    TemplateRecord record={};
    memcpy(record.id,info.id,strlen(info.id)+1);
    memcpy(record.name,info.displayName,strlen(info.displayName)+1);
    memcpy(record.description,info.description,strlen(info.description)+1);
    record.width=info.widthMm;record.height=info.heightMm;
    memcpy(record.file,zplName,strlen(zplName)+1);
    memcpy(record.preview,pngName,strlen(pngName)+1);
    memcpy(record.manifest,jsonName,strlen(jsonName)+1);
    TemplateRecord previous={};bool existed=false;
    if(!upsertTemplateRecord(record,previous,existed)){
        (void)templateTarRemoveAssetSet(base);
        (void)commonAppFileRemove(TEMPLATE_TAR_JOURNAL_PATH);
        (void)commonAppFileRemove(archivePath);
        return false;
    }
    if(existed)(void)templateTarRemovePreviousAssets(previous);
    (void)commonAppFileRemove(TEMPLATE_TAR_JOURNAL_PATH);
    (void)commonAppFileRemove(archivePath);
    (void)loadSelectedTemplateCatalog();
    return true;
}

inline bool templateTarWriteOctal(uint8_t* output,size_t capacity,size_t value)
{
    if(output==nullptr||capacity<2)return false;
    char number[24];
    const int length=snprintf(number,sizeof(number),"%0*lo",
        static_cast<int>(capacity-1),static_cast<unsigned long>(value));
    if(length<=0||static_cast<size_t>(length)>=capacity)return false;
    memset(output,0,capacity);memcpy(output,number,capacity-1);output[capacity-1]=' ';
    return true;
}

inline bool templateTarMakeHeader(const char* name,size_t size,uint8_t* header)
{
    if(name==nullptr||header==nullptr||strlen(name)>=100)return false;
    memset(header,0,512);memcpy(header,name,strlen(name));
    if(!templateTarWriteOctal(header+100,8,0644)||
       !templateTarWriteOctal(header+108,8,0)||
       !templateTarWriteOctal(header+116,8,0)||
       !templateTarWriteOctal(header+124,12,size)||
       !templateTarWriteOctal(header+136,12,0))return false;
    memset(header+148,' ',8);header[156]='0';
    memcpy(header+257,"ustar",5);header[262]=0;header[263]='0';header[264]='0';
    memcpy(header+265,"ScalePrinter",12);memcpy(header+297,"ScalePrinter",12);
    size_t sum=0;for(size_t i=0;i<512;++i)sum+=header[i];
    char checksum[8];const int length=snprintf(checksum,sizeof(checksum),"%06lo",static_cast<unsigned long>(sum));
    if(length!=6)return false;
    memcpy(header+148,checksum,6);header[154]=' ';header[155]=0;
    return true;
}

struct TemplateTarExportFile {
    char path[80];
    char name[64];
    size_t size;
    size_t headerOffset;
    size_t dataOffset;
    size_t paddedSize;
};

inline bool templateTarBuildExportChunk(const TemplateRecord& record,size_t offset,
                                        uint8_t* output,size_t capacity,
                                        size_t& totalSize,size_t& bytesRead)
{
    totalSize=0;bytesRead=0;
    if(output==nullptr||capacity==0||capacity>512||
       !record.manifest[0]||!catalogIdentifierValid(record.id))return false;
    TemplateTarExportFile files[3]={};
    const char* assetNames[3]={record.file,record.preview,record.manifest};
    const char* extensions[3]={".zpl",".png",".json"};
    size_t cursor=0;
    for(uint8_t i=0;i<3;++i){
        const bool validAsset=i==0?catalogAssetNameValid(assetNames[i],false):
            (i==1?catalogAssetNameValid(assetNames[i],true):
                  catalogManifestNameValid(assetNames[i]));
        if(!validAsset)return false;
        const int pathLength=snprintf(files[i].path,sizeof(files[i].path),
                                      "/templates/%s",assetNames[i]);
        const int nameLength=snprintf(files[i].name,sizeof(files[i].name),
                                      "%s%s",record.id,extensions[i]);
        if(pathLength<=0||static_cast<size_t>(pathLength)>=sizeof(files[i].path)||
           nameLength<=0||static_cast<size_t>(nameLength)>=sizeof(files[i].name)||
           !commonAppFileSize(files[i].path,files[i].size))return false;
        const size_t sizeLimit=i==0?TEMPLATE_TAR_MAX_ZPL_BYTES:
            (i==1?TEMPLATE_TAR_MAX_PNG_BYTES:TEMPLATE_TAR_MAX_JSON_BYTES);
        if(files[i].size==0||files[i].size>sizeLimit)return false;
        files[i].headerOffset=cursor;files[i].dataOffset=cursor+512;
        files[i].paddedSize=(files[i].size+511)&~static_cast<size_t>(511);
        cursor+=512+files[i].paddedSize;
    }
    totalSize=cursor+1024;
    if(totalSize>TEMPLATE_TAR_MAX_ARCHIVE_BYTES||offset>=totalSize)return false;
    bytesRead=totalSize-offset<capacity?totalSize-offset:capacity;
    memset(output,0,bytesRead);
    const size_t chunkEnd=offset+bytesRead;
    for(uint8_t i=0;i<3;++i){
        const size_t headerEnd=files[i].headerOffset+512;
        const size_t dataEnd=files[i].dataOffset+files[i].size;
        const size_t paddedEnd=files[i].dataOffset+files[i].paddedSize;
        uint8_t header[512];
        if(!templateTarMakeHeader(files[i].name,files[i].size,header))return false;
        const size_t headerStart=offset>files[i].headerOffset?offset:files[i].headerOffset;
        const size_t headerStop=chunkEnd<headerEnd?chunkEnd:headerEnd;
        if(headerStart<headerStop)
            memcpy(output+(headerStart-offset),header+(headerStart-files[i].headerOffset),
                   headerStop-headerStart);
        const size_t dataStart=offset>files[i].dataOffset?offset:files[i].dataOffset;
        const size_t dataStop=chunkEnd<dataEnd?chunkEnd:dataEnd;
        if(dataStart<dataStop){
            size_t actual=0,read=0;
            if(!commonAppFileReadAt(files[i].path,dataStart-files[i].dataOffset,
                output+(dataStart-offset),dataStop-dataStart,actual,read)||
                actual!=files[i].size||read!=dataStop-dataStart)return false;
        }
        (void)paddedEnd;
    }
    return true;
}

struct TemplateTarExportLookup {
    const char* id;
    TemplateRecord record;
    bool found;
};

inline bool captureTemplateTarExportRecord(const TemplateRecord& record,void* context)
{
    TemplateTarExportLookup* lookup=static_cast<TemplateTarExportLookup*>(context);
    if(lookup==nullptr)return false;
    if(strcmp(record.id,lookup->id)==0){lookup->record=record;lookup->found=true;}
    return true;
}

inline bool templateTarExportChunkById(const char* id,size_t offset,uint8_t* output,
                                        size_t capacity,size_t& total,size_t& bytesRead)
{
    if(!catalogIdentifierValid(id))return false;
    size_t fileLength=0;
    if(!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH,fileLength))return false;
    CatalogFileReader reader={{0},0,0,fileLength,false};
    TemplateTarExportLookup lookup={};lookup.id=id;
    uint8_t count=0;
    const bool parsed=parseTemplateCatalog(readCatalogByte,&reader,fileLength,
        captureTemplateTarExportRecord,&lookup,count);
    commonAppFileClose();
    if(!parsed||reader.failed||!lookup.found||
       !validateStoredTemplateAssets(lookup.record))return false;
    return templateTarBuildExportChunk(lookup.record,offset,output,capacity,total,bytesRead);
}

} // namespace scaleprinter
