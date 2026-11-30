#ifndef HUMNO_CATALOG_FILES_H
#define HUMNO_CATALOG_FILES_H

#include "document.h"

typedef enum catalog_file_class {
    CATALOG_FILE_NONE,
    CATALOG_FILE_SETTINGS,
    CATALOG_FILE_PORTABLE,
    CATALOG_FILE_BACKUP,
    CATALOG_FILE_LOCAL,
} catalog_file_class;

typedef struct catalog_file_match {
    catalog_file_class file_class;
    /** The pattern as the entry lists it, borrowed from the files table; NULL when nothing matched. */
    const char *pattern;
    /** The pattern with every `*` replaced by the segment it matched, owned; NULL when nothing matched. The folder
     * of any one segment gives `IntelliJIdea2025.2/` for `IntelliJIdea2025.2/options/x.xml`. */
    char *instance;
    bool encrypted;
} catalog_file_match;

/**
 * The class of a path inside a location by an app entry's files table (NULL is an app with no files). A path that
 * ends in `/` is a folder. `*` matches one segment, a pattern ending in `/` that folder and everything below, any
 * other pattern exactly that path, and `.` everything.
 *
 * @implNote The most specific pattern wins: more segments, then more segments that are not `*`, then an exact path
 * over a folder. `.` has no segments, so every other pattern carves out of it.
 */
catalog_file_match catalog_files_classify(const document_node *files, const char *path);
void catalog_files_match_free(catalog_file_match *match);
const char *catalog_files_class_name(catalog_file_class file_class);

#endif
