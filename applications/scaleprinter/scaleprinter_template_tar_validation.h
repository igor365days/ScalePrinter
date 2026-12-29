#pragma once

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "scaleprinter_catalog_repository.h"
#include "scaleprinter_template_tar.h"

namespace scaleprinter {

struct TemplateStoredAssetReader {
    const char* path;
    size_t size;
};

inline bool templateStoredAssetReadAt(void* context, size_t offset,
                                      uint8_t* output, size_t length)
{
    TemplateStoredAssetReader* reader =
        static_cast<TemplateStoredAssetReader*>(context);
    if (reader == nullptr || reader->path == nullptr || output == nullptr ||
        offset > reader->size || length > reader->size - offset) return false;
    size_t actual = 0, bytesRead = 0;
    return commonAppFileReadAt(reader->path, offset, output, length,
                               actual, bytesRead) &&
           actual == reader->size && bytesRead == length;
}

inline bool templateStoredAssetOpen(const char* filename,
                                    TemplateStoredAssetReader& reader,
                                    size_t maximum)
{
    if (filename == nullptr || filename[0] == '\0' ||
        strchr(filename, '/') != nullptr || strchr(filename, '\\') != nullptr)
        return false;
    char path[80];
    const int length = snprintf(path, sizeof(path), "/templates/%s", filename);
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(path)) return false;
    size_t size = 0;
    if (!commonAppFileSize(path, size) || size == 0 || size > maximum) return false;
    reader.path = path;
    reader.size = size;
    // The path is copied into caller-owned storage by the wrapper below.
    return true;
}

struct TemplateStoredAssetSet {
    char paths[3][80];
    size_t sizes[3];
};

inline bool templateStoredAssetOpenPath(const char* filename, char* path,
                                        size_t capacity, size_t& size,
                                        size_t maximum)
{
    size = 0;
    if (filename == nullptr || filename[0] == '\0' ||
        strchr(filename, '/') != nullptr || strchr(filename, '\\') != nullptr)
        return false;
    const int length = snprintf(path, capacity, "/templates/%s", filename);
    return length > 0 && static_cast<size_t>(length) < capacity &&
           commonAppFileSize(path, size) && size != 0 && size <= maximum;
}

inline bool validateStoredTemplateAssets(const TemplateRecord& record)
{
    if (!catalogIdentifierValid(record.id) ||
        !catalogAssetNameValid(record.file, false) ||
        !catalogAssetNameValid(record.preview, true) ||
        !catalogManifestNameValid(record.manifest)) return false;

    TemplateStoredAssetSet assets = {};
    const size_t limits[3] = {TEMPLATE_TAR_MAX_ZPL_BYTES,
                              TEMPLATE_TAR_MAX_PNG_BYTES,
                              TEMPLATE_TAR_MAX_JSON_BYTES};
    const char* names[3] = {record.file, record.preview, record.manifest};
    for (uint8_t i = 0; i < 3; ++i)
        if (!templateStoredAssetOpenPath(names[i], assets.paths[i],
                sizeof(assets.paths[i]), assets.sizes[i], limits[i])) return false;

    TemplateTarInfo info = {};
    size_t actual = 0, bytesRead = 0;
    if (assets.sizes[2] >= TEMPLATE_TAR_VALIDATION_CAPACITY ||
        !commonAppFileReadAt(assets.paths[2], 0,
            reinterpret_cast<uint8_t*>(templateTarValidationBuffer),
            assets.sizes[2], actual, bytesRead) ||
        actual != assets.sizes[2] || bytesRead != assets.sizes[2])
        return false;
    templateTarValidationBuffer[assets.sizes[2]] = '\0';
    if (!templateTarValidateJson(
            reinterpret_cast<const uint8_t*>(templateTarValidationBuffer),
            assets.sizes[2], info) ||
        strcmp(info.id, record.id) != 0 ||
        info.widthMm != record.width || info.heightMm != record.height)
        return false;

    TemplateStoredAssetReader reader = {};
    TemplateTarMember member = {};
    member.dataOffset = 0;
    member.size = assets.sizes[0];
    reader.path = assets.paths[0]; reader.size = assets.sizes[0];
    if (!templateTarValidateZpl(templateStoredAssetReadAt, &reader, member, info))
        return false;

    member.size = assets.sizes[1];
    reader.path = assets.paths[1]; reader.size = assets.sizes[1];
    if (!templateTarValidatePng(templateStoredAssetReadAt, &reader, member,
                                info.widthDots, info.heightDots)) return false;

    char actualDigest[65];
    member.size = assets.sizes[0];
    reader.path = assets.paths[0]; reader.size = assets.sizes[0];
    if (!templateTarShaMember(templateStoredAssetReadAt, &reader, member,
                              actualDigest) ||
        strcmp(actualDigest, info.zplSha256) != 0) return false;
    member.size = assets.sizes[1];
    reader.path = assets.paths[1]; reader.size = assets.sizes[1];
    if (!templateTarShaMember(templateStoredAssetReadAt, &reader, member,
                              actualDigest) ||
        strcmp(actualDigest, info.pngSha256) != 0) return false;
    member.size = assets.sizes[2];
    reader.path = assets.paths[2]; reader.size = assets.sizes[2];
    return templateTarShaMember(templateStoredAssetReadAt, &reader, member,
                                actualDigest, info.jsonDigestOffset) &&
           strcmp(actualDigest, info.jsonSha256) == 0;
}

struct TemplateStoredLookup {
    const char* id;
    TemplateRecord record;
    bool found;
};
inline bool captureTemplateStoredLookup(const TemplateRecord& record, void* context)
{
    TemplateStoredLookup* lookup = static_cast<TemplateStoredLookup*>(context);
    if (lookup == nullptr) return false;
    if (strcmp(record.id, lookup->id) == 0) {
        lookup->record = record;
        lookup->found = true;
    }
    return true;
}
inline bool validateTemplateAssetsById(const char* id)
{
    if (!catalogIdentifierValid(id)) return false;
    size_t fileLength = 0;
    if (!commonAppFileOpenRead(TEMPLATE_CATALOG_PATH, fileLength)) return false;
    CatalogFileReader reader = {{0}, 0, 0, fileLength, false};
    TemplateStoredLookup lookup = {};
    lookup.id = id;
    uint8_t count = 0;
    const bool parsed = parseTemplateCatalog(readCatalogByte, &reader,
        fileLength, captureTemplateStoredLookup, &lookup, count);
    commonAppFileClose();
    return parsed && !reader.failed && lookup.found &&
           validateStoredTemplateAssets(lookup.record);
}

} // namespace scaleprinter
