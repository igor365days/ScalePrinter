#pragma once

#include "scaleprinter_template_tar_storage.h"

// Recover the last committed catalogs before discarding abandoned upload data.
// These paths are fixed APPLICATION-owned names; cleanup is bounded and does
// not allocate a directory listing or a temporary buffer.
namespace scaleprinter {

// Install a validated temporary catalog without discarding the previous one
// until the replacement rename succeeds. A failed rollback leaves the backup
// in place for recoverInterruptedUploadFiles() on the next startup.
inline bool commitCatalogImport(const char* temporaryPath,
                                const char* targetPath,
                                const char* backupPath,
                                bool& rollbackFailed,
                                bool& backupCleanupFailed)
{
    rollbackFailed = false;
    backupCleanupFailed = false;
    if (!commonAppFileRemove(backupPath)) return false;

    const bool hadTarget = commonAppFileExists(targetPath);
    if (hadTarget && !commonAppFileRename(targetPath, backupPath))
        return false;

    if (!commonAppFileRename(temporaryPath, targetPath)) {
        if (hadTarget && !commonAppFileRename(backupPath, targetPath))
            rollbackFailed = true;
        return false;
    }

    if (hadTarget && !commonAppFileRemove(backupPath))
        backupCleanupFailed = true;
    return true;
}

inline bool recoverInterruptedUploadFiles()
{
    if (!recoverProductCatalogBackup() || !recoverTemplateCatalogBackup() ||
        !recoverInterruptedTemplateInstall())
        return false;

    return commonAppFileRemove("/template.tar.tmp") &&
           commonAppFileRemove("/products.tmp") &&
           commonAppFileRemove("/templates.tmp") &&
           commonAppFileRemove("/upload.tmp");
}

} // namespace scaleprinter
