#include "catalog_files.h"

#include "text.h"

#include <stdlib.h>
#include <string.h>

typedef struct class_list {
    const char *key;
    catalog_file_class file_class;
} class_list;

static const class_list CLASS_LISTS[] = {
    { "settings", CATALOG_FILE_SETTINGS },
    { "portable", CATALOG_FILE_PORTABLE },
    { "backup", CATALOG_FILE_BACKUP },
    { "local", CATALOG_FILE_LOCAL },
};

typedef struct specificity {
    size_t segments;
    size_t literal_segments;
    bool exact;
} specificity;

typedef struct pattern_match {
    bool matched;
    specificity rank;
    size_t instance_length;
    bool is_folder;
} pattern_match;

typedef struct segment {
    const char *start;
    size_t length;
} segment;

static segment segment_at(const char *start, const char *end) {
    const char *separator = memchr(start, '/', (size_t)(end - start));
    segment found = { start, (size_t)((separator == NULL ? end : separator) - start) };
    return found;
}

static bool is_wildcard(segment pattern) {
    return pattern.length == 1 && pattern.start[0] == '*';
}

static bool segment_matches(segment pattern, segment path) {
    return is_wildcard(pattern) ? path.length > 0
                       : pattern.length == path.length && memcmp(pattern.start, path.start, path.length) == 0;
}

static bool ends_with_separator(const char *text, size_t length) {
    return length > 0 && text[length - 1] == '/';
}

static pattern_match match_pattern(const char *pattern, const char *path) {
    pattern_match result = { 0 };
    if (strcmp(pattern, ".") == 0) {
        result.matched = true;
        return result;
    }
    size_t pattern_length = strlen(pattern);
    size_t path_length = strlen(path);
    bool path_is_folder = ends_with_separator(path, path_length);
    result.is_folder = ends_with_separator(pattern, pattern_length);
    const char *pattern_end = pattern + pattern_length - (result.is_folder ? 1 : 0);
    const char *path_end = path + path_length - (path_is_folder ? 1 : 0);
    const char *pattern_cursor = pattern;
    const char *path_cursor = path;
    while (pattern_cursor < pattern_end) {
        if (path_cursor >= path_end) {
            return result;
        }
        segment pattern_segment = segment_at(pattern_cursor, pattern_end);
        segment path_segment = segment_at(path_cursor, path_end);
        if (!segment_matches(pattern_segment, path_segment)) {
            return result;
        }
        result.rank.segments++;
        result.rank.literal_segments += is_wildcard(pattern_segment) ? 0 : 1;
        pattern_cursor = pattern_segment.start + pattern_segment.length + 1;
        path_cursor = path_segment.start + path_segment.length + 1;
        result.instance_length = (size_t)(path_segment.start + path_segment.length - path);
    }
    bool path_goes_deeper = path_cursor < path_end;
    result.rank.exact = !result.is_folder;
    result.matched = result.is_folder ? path_goes_deeper || path_is_folder : !path_goes_deeper;
    return result;
}

static bool is_more_specific(specificity candidate, specificity best) {
    if (candidate.segments != best.segments) {
        return candidate.segments > best.segments;
    }
    if (candidate.literal_segments != best.literal_segments) {
        return candidate.literal_segments > best.literal_segments;
    }
    return candidate.exact && !best.exact;
}

static char *instance_of(const char *pattern, const char *path, const pattern_match *match) {
    if (strcmp(pattern, ".") == 0) {
        return text_duplicate(".");
    }
    return text_format("%.*s%s", (int)match->instance_length, path, match->is_folder ? "/" : "");
}

static bool lists_string(const document_node *files, const char *key, const char *value) {
    const document_node *list = document_get(files, key);
    for (size_t index = 0; list != NULL && list->kind == DOCUMENT_ARRAY && index < list->child_count; index++) {
        const document_node *item = list->children[index];
        if (item->kind == DOCUMENT_STRING && strcmp(item->string_value, value) == 0) {
            return true;
        }
    }
    return false;
}

catalog_file_match catalog_files_classify(const document_node *files, const char *path) {
    catalog_file_match best = { CATALOG_FILE_NONE, NULL, NULL, false };
    pattern_match best_match = { 0 };
    for (size_t class_index = 0; files != NULL && class_index < COUNT_OF(CLASS_LISTS); class_index++) {
        const document_node *list = document_get(files, CLASS_LISTS[class_index].key);
        for (size_t index = 0; list != NULL && list->kind == DOCUMENT_ARRAY && index < list->child_count; index++) {
            const document_node *item = list->children[index];
            if (item->kind != DOCUMENT_STRING) {
                continue;
            }
            pattern_match candidate = match_pattern(item->string_value, path);
            if (candidate.matched && (best.pattern == NULL || is_more_specific(candidate.rank, best_match.rank))) {
                best.file_class = CLASS_LISTS[class_index].file_class;
                best.pattern = item->string_value;
                best_match = candidate;
            }
        }
    }
    if (best.pattern != NULL) {
        best.instance = instance_of(best.pattern, path, &best_match);
        best.encrypted = best.file_class == CATALOG_FILE_SETTINGS && lists_string(files, "encrypted", best.pattern);
    }
    return best;
}

void catalog_files_match_free(catalog_file_match *match) {
    free(match->instance);
    match->instance = NULL;
    match->pattern = NULL;
    match->file_class = CATALOG_FILE_NONE;
    match->encrypted = false;
}

const char *catalog_files_class_name(catalog_file_class file_class) {
    for (size_t index = 0; index < COUNT_OF(CLASS_LISTS); index++) {
        if (CLASS_LISTS[index].file_class == file_class) {
            return CLASS_LISTS[index].key;
        }
    }
    return "none";
}
