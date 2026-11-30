#include "catalog_app_data.h"

#include "catalog_files.h"
#include "text.h"

#include <stdlib.h>
#include <string.h>

typedef struct location_rule {
    const char *key;
    const char *const *prefixes;
    size_t prefix_count;
    const char *expected;
} location_rule;

static const char *const WINDOWS_PREFIXES[] = { "%APPDATA%", "%LOCALAPPDATA%", "%USERPROFILE%" };
static const char *const HOME_PREFIXES[] = { "~" };
static const char *const FLATPAK_PREFIXES[] = { "~/.var/app" };

static const location_rule LOCATION_RULES[] = {
    { "windows", WINDOWS_PREFIXES, COUNT_OF(WINDOWS_PREFIXES), "%APPDATA%, %LOCALAPPDATA% or %USERPROFILE%" },
    { "linux", HOME_PREFIXES, COUNT_OF(HOME_PREFIXES), "~" },
    { "flatpak", FLATPAK_PREFIXES, COUNT_OF(FLATPAK_PREFIXES), "~/.var/app/" },
    { "macos", HOME_PREFIXES, COUNT_OF(HOME_PREFIXES), "~" },
};

static const char *const LOCATION_KEYS[] = { "windows", "linux", "flatpak", "macos" };
static const char *const FILE_KEYS[] = { "settings", "encrypted", "portable", "backup",
                                         "local",    "own_sync",  "priority" };
/** @implNote encrypted is not a class of its own: its paths are also in settings, so it is left out here. */
static const char *const FILE_CLASSES[] = { "settings", "portable", "backup", "local" };
static const char *const PATH_LISTS[] = { "settings", "encrypted", "portable", "backup", "local" };
static const char *const SYNCED_CLASSES[] = { "settings", "encrypted", "portable", "backup" };
/** The classes the layered sync carries as synced folders. */
static const char *const CARRIED_CLASSES[] = { "portable", "backup" };
static const long long HIGHEST_PRIORITY = 100;
/** @implNote config.files is written on the installed Linux system, so only the locations it can land in count. */
static const char *const CONFIG_FILE_LOCATIONS[] = { "linux", "flatpak" };

/** @implNote The folder must end at a separator, so "~user" or "%APPDATA%x" is not read as a known folder. */
static bool starts_with_folder(const char *path, const char *folder) {
    size_t length = strlen(folder);
    return strncmp(path, folder, length) == 0 && (path[length] == '\0' || path[length] == '/');
}

static const location_rule *location_rule_of(const char *key) {
    for (size_t index = 0; index < COUNT_OF(LOCATION_RULES); index++) {
        if (strcmp(LOCATION_RULES[index].key, key) == 0) {
            return &LOCATION_RULES[index];
        }
    }
    return NULL;
}

static bool check_location(const document_node *location, error_list *errors) {
    const location_rule *rule = location_rule_of(location->key);
    if (rule == NULL) {
        return true;
    }
    if (location->kind != DOCUMENT_STRING) {
        document_error(errors, location, "must be a string, found %s", document_kind_name(location->kind));
        return false;
    }
    const char *path = location->string_value;
    if (strchr(path, '\\') != NULL) {
        document_error(errors, location, "'%s' uses a backslash: write paths with forward slashes", path);
        return false;
    }
    for (size_t index = 0; index < rule->prefix_count; index++) {
        if (starts_with_folder(path, rule->prefixes[index])) {
            return true;
        }
    }
    document_error(errors, location, "'%s' must start with %s", path, rule->expected);
    return false;
}

static bool check_locations(const document_node *locations, error_list *errors) {
    bool valid = document_check_keys(locations, LOCATION_KEYS, COUNT_OF(LOCATION_KEYS), errors);
    if (locations->child_count == 0) {
        document_error(errors, locations, "names no location");
        valid = false;
    }
    for (size_t index = 0; index < locations->child_count; index++) {
        valid = check_location(locations->children[index], errors) && valid;
    }
    return valid;
}

static bool is_plain_segment(const char *segment, size_t length) {
    bool is_dot = length == 1 && segment[0] == '.';
    bool is_parent = length == 2 && segment[0] == '.' && segment[1] == '.';
    return length > 0 && !is_dot && !is_parent;
}

/**
 * @implNote Only one spelling of a path is accepted (no "./a", "a//b" or "a/../b"), so the rule that a path is in
 * one class cannot be dodged by writing the same path two ways.
 */
static bool is_normal_relative_path(const char *path) {
    if (strcmp(path, ".") == 0) {
        return true;
    }
    if (path[0] == '\0' || path[0] == '/' || path[0] == '~' || path[0] == '%' || strpbrk(path, ":\\") != NULL) {
        return false;
    }
    size_t length = strlen(path);
    size_t end_of_segments = path[length - 1] == '/' ? length - 1 : length;
    for (size_t start = 0; start <= end_of_segments;) {
        const char *separator = memchr(path + start, '/', end_of_segments - start);
        size_t end = separator == NULL ? end_of_segments : (size_t)(separator - path);
        if (!is_plain_segment(path + start, end - start)) {
            return false;
        }
        start = end + 1;
    }
    return true;
}

static bool check_file_list(const document_node *files, const char *key, bool *is_string_list, error_list *errors) {
    string_list values;
    string_list_init(&values);
    *is_string_list = document_string_list(files, key, &values, errors);
    string_list_free(&values);
    if (!*is_string_list) {
        return false;
    }
    bool valid = true;
    const document_node *list = document_get(files, key);
    for (size_t index = 0; list != NULL && index < list->child_count; index++) {
        const document_node *path = list->children[index];
        if (!is_normal_relative_path(path->string_value)) {
            document_error(errors, path,
                           "'%s' must be a path inside the location: relative, forward slashes, no ':', "
                           "and no '.', '..' or empty segment",
                           path->string_value);
            valid = false;
        }
    }
    return valid;
}

static size_t list_length(const document_node *files, const char *key) {
    const document_node *list = document_get(files, key);
    return list == NULL ? 0 : list->child_count;
}

static bool check_each_path_in_one_class(const document_node *files, error_list *errors) {
    string_list seen;
    string_list_init(&seen);
    bool valid = true;
    for (size_t class_index = 0; class_index < COUNT_OF(FILE_CLASSES); class_index++) {
        const document_node *list = document_get(files, FILE_CLASSES[class_index]);
        for (size_t index = 0; list != NULL && index < list->child_count; index++) {
            if (!string_list_add_unique(&seen, list->children[index]->string_value)) {
                document_error(errors, list->children[index], "'%s' is listed in more than one class, or twice",
                               list->children[index]->string_value);
                valid = false;
            }
        }
    }
    string_list_free(&seen);
    return valid;
}

static bool check_encrypted_are_settings(const document_node *files, error_list *errors) {
    const document_node *encrypted = document_get(files, "encrypted");
    const document_node *settings = document_get(files, "settings");
    bool valid = true;
    for (size_t index = 0; encrypted != NULL && index < encrypted->child_count; index++) {
        bool found = false;
        for (size_t setting = 0; settings != NULL && setting < settings->child_count; setting++) {
            found = found || strcmp(settings->children[setting]->string_value,
                                    encrypted->children[index]->string_value) == 0;
        }
        if (!found) {
            document_error(errors, encrypted->children[index], "'%s' is not in settings: only a setting is encrypted",
                           encrypted->children[index]->string_value);
            valid = false;
        }
    }
    return valid;
}

static bool check_own_sync(const document_node *files, error_list *errors) {
    bool own_sync = false;
    if (!document_optional_boolean(files, "own_sync", false, &own_sync, errors)) {
        return false;
    }
    bool valid = true;
    for (size_t index = 0; own_sync && index < COUNT_OF(SYNCED_CLASSES); index++) {
        if (list_length(files, SYNCED_CLASSES[index]) > 0) {
            document_error(errors, document_get(files, SYNCED_CLASSES[index]),
                           "the app syncs itself (own_sync), so only local may be listed");
            valid = false;
        }
    }
    return valid;
}

/** @implNote A carried path is one synced folder, so it is a folder and names no `*`, which has no fixed folder. */
static bool is_carried_folder(const char *path) {
    size_t length = strlen(path);
    bool is_folder = strcmp(path, ".") == 0 || path[length - 1] == '/';
    return is_folder && strchr(path, '*') == NULL;
}

static bool check_carried_folders(const document_node *files, error_list *errors) {
    bool valid = true;
    for (size_t class_index = 0; class_index < COUNT_OF(CARRIED_CLASSES); class_index++) {
        const document_node *list = document_get(files, CARRIED_CLASSES[class_index]);
        for (size_t index = 0; list != NULL && index < list->child_count; index++) {
            if (!is_carried_folder(list->children[index]->string_value)) {
                document_error(errors, list->children[index],
                               "'%s' must be a folder ('.' or ending in '/') without '*': it is carried as one "
                               "synced folder",
                               list->children[index]->string_value);
                valid = false;
            }
        }
    }
    return valid;
}

static bool check_priority(const document_node *files, error_list *errors) {
    long long priority = -1;
    if (!document_optional_integer(files, "priority", -1, &priority, errors)) {
        return false;
    }
    const document_node *node = document_get(files, "priority");
    bool lists_portable = list_length(files, "portable") > 0;
    if (node == NULL && lists_portable) {
        document_error(errors, document_get(files, "portable"), "lists paths, so files.priority is required");
        return false;
    }
    if (node != NULL && !lists_portable) {
        document_error(errors, node, "only portable paths have a priority, and none is listed");
        return false;
    }
    if (node != NULL && (priority < 0 || priority > HIGHEST_PRIORITY)) {
        document_error(errors, node, "%lld is not a priority from 0 to %lld", priority, HIGHEST_PRIORITY);
        return false;
    }
    return true;
}

static bool lists_any_path(const document_node *files) {
    for (size_t index = 0; index < COUNT_OF(FILE_CLASSES); index++) {
        if (list_length(files, FILE_CLASSES[index]) > 0) {
            return true;
        }
    }
    return false;
}

static bool check_files(const document_node *entry, const document_node *files, error_list *errors) {
    bool valid = document_check_keys(files, FILE_KEYS, COUNT_OF(FILE_KEYS), errors);
    bool all_string_lists = true;
    for (size_t index = 0; index < COUNT_OF(PATH_LISTS); index++) {
        bool is_string_list = true;
        valid = check_file_list(files, PATH_LISTS[index], &is_string_list, errors) && valid;
        all_string_lists = all_string_lists && is_string_list;
    }
    valid = check_own_sync(files, errors) && valid;
    if (!all_string_lists) {
        return false;
    }
    valid = check_each_path_in_one_class(files, errors) && valid;
    valid = check_encrypted_are_settings(files, errors) && valid;
    valid = check_carried_folders(files, errors) && valid;
    valid = check_priority(files, errors) && valid;
    if (lists_any_path(files) && document_get(entry, "locations") == NULL) {
        document_error(errors, files, "lists paths but the app has no locations they are inside of");
        valid = false;
    }
    return valid;
}

static const char *without_home(const char *path) {
    return strncmp(path, "~/", 2) == 0 ? path + 2 : path;
}

static const char *path_inside_location(const char *path, const char *location) {
    const char *relative_path = without_home(path);
    const char *relative_location = without_home(location);
    if (!starts_with_folder(relative_path, relative_location)) {
        return NULL;
    }
    const char *inside = relative_path + strlen(relative_location);
    return inside[0] == '/' ? inside + 1 : inside;
}

static const char *settings_location_of(const document_node *locations, const document_node *files, const char *path) {
    for (size_t index = 0; index < COUNT_OF(CONFIG_FILE_LOCATIONS); index++) {
        const document_node *location = document_get(locations, CONFIG_FILE_LOCATIONS[index]);
        const char *inside = location != NULL && location->kind == DOCUMENT_STRING
                                 ? path_inside_location(path, location->string_value)
                                 : NULL;
        if (inside == NULL || inside[0] == '\0') {
            continue;
        }
        catalog_file_match match = catalog_files_classify(files, inside);
        bool is_setting = match.file_class == CATALOG_FILE_SETTINGS;
        catalog_files_match_free(&match);
        if (is_setting) {
            return CONFIG_FILE_LOCATIONS[index];
        }
    }
    return NULL;
}

static bool check_config_files_are_not_settings(const document_node *entry, const document_node *locations,
                                                const document_node *files, error_list *errors) {
    const document_node *config = document_get(entry, "config");
    const document_node *config_files = config != NULL && config->kind == DOCUMENT_TABLE
                                            ? document_get(config, "files")
                                            : NULL;
    bool valid = true;
    for (size_t index = 0; config_files != NULL && config_files->kind == DOCUMENT_ARRAY &&
                           index < config_files->child_count;
         index++) {
        const document_node *item = config_files->children[index];
        const document_node *path = item->kind == DOCUMENT_TABLE ? document_get(item, "path") : NULL;
        if (path == NULL || path->kind != DOCUMENT_STRING) {
            continue;
        }
        const char *location = settings_location_of(locations, files, path->string_value);
        if (location != NULL) {
            document_error(errors, path,
                           "'%s' is a setting of this app (locations.%s): the setup tool owns it through chezmoi, "
                           "so config.files may not write it",
                           path->string_value, location);
            valid = false;
        }
    }
    return valid;
}

static const document_node *find_dotted(const document_node *entry, const char *dotted) {
    char *copy = text_duplicate(dotted);
    const document_node *node = entry;
    for (char *segment = copy; node != NULL && segment != NULL;) {
        char *dot = strchr(segment, '.');
        if (dot != NULL) {
            *dot = '\0';
        }
        node = node->kind == DOCUMENT_TABLE ? document_get(node, segment) : NULL;
        segment = dot == NULL ? NULL : dot + 1;
    }
    free(copy);
    return node;
}

static bool check_unverified(const document_node *entry, error_list *errors) {
    string_list keys;
    string_list_init(&keys);
    bool valid = document_string_list(entry, "unverified", &keys, errors);
    string_list_free(&keys);
    if (!valid) {
        return false;
    }
    const document_node *list = document_get(entry, "unverified");
    for (size_t index = 0; list != NULL && index < list->child_count; index++) {
        if (find_dotted(entry, list->children[index]->string_value) == NULL) {
            document_error(errors, list->children[index], "'%s' names no key of this entry",
                           list->children[index]->string_value);
            valid = false;
        }
    }
    return valid;
}

bool catalog_validate_app_data(const document_node *entry, error_list *errors) {
    const document_node *locations = NULL;
    const document_node *files = NULL;
    const char *notes = NULL;
    string_list sources;
    string_list_init(&sources);
    bool valid = document_string_list(entry, "sources", &sources, errors);
    string_list_free(&sources);
    valid = document_optional_string(entry, "notes", NULL, &notes, errors) && valid;
    valid = check_unverified(entry, errors) && valid;
    if (document_optional_table(entry, "locations", &locations, errors)) {
        valid = (locations == NULL || check_locations(locations, errors)) && valid;
    } else {
        valid = false;
    }
    if (document_optional_table(entry, "files", &files, errors)) {
        valid = (files == NULL || check_files(entry, files, errors)) && valid;
    } else {
        valid = false;
    }
    if (locations != NULL && locations->kind == DOCUMENT_TABLE && files != NULL && files->kind == DOCUMENT_TABLE) {
        valid = check_config_files_are_not_settings(entry, locations, files, errors) && valid;
    }
    return valid;
}
