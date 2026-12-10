#pragma once

#include "scaleprinter_catalog_repository.h"

// Recover the last committed catalogs before discarding abandoned upload data.
// These paths are fixed APPLICATION-owned names; cleanup is bounded and does
// not allocate a directory listing or a temporary buffer.
namespace scaleprinter {

inline bool recoverInterruptedUploadFiles()
{
    if (!recoverProductCatalogBackup() || !recoverTemplateCatalogBackup())
        return false;

    return commonAppFileRemove("/products.tmp") &&
           commonAppFileRemove("/templates.tmp") &&
           commonAppFileRemove("/upload.tmp");
}

} // namespace scaleprinter
