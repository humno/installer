#include "catalog_files.h"
#include "text.h"
#include "utest.h"

#include <stdio.h>
#include <string.h>

typedef struct expected_match {
    const char *path;
    catalog_file_class file_class;
    const char *pattern;
    const char *instance;
    bool encrypted;
} expected_match;

static document_node *parse_files(const char *text) {
    error_list errors;
    error_list_init(&errors);
    document_node *files = document_parse_toml(text, "files.toml", &errors);
    error_list_free(&errors);
    return files;
}

static bool matches_as_expected(const document_node *files, const expected_match *expected) {
    catalog_file_match match = catalog_files_classify(files, expected->path);
    bool same_pattern = expected->pattern == NULL ? match.pattern == NULL
                                                  : match.pattern != NULL && strcmp(expected->pattern, match.pattern) == 0;
    bool same_instance = expected->instance == NULL
                             ? match.instance == NULL
                             : match.instance != NULL && strcmp(expected->instance, match.instance) == 0;
    bool same = match.file_class == expected->file_class && same_pattern && same_instance &&
                match.encrypted == expected->encrypted;
    if (!same) {
        printf("%s: %s '%s' '%s'%s\n", expected->path, catalog_files_class_name(match.file_class),
               match.pattern == NULL ? "(none)" : match.pattern, match.instance == NULL ? "(none)" : match.instance,
               match.encrypted ? " encrypted" : "");
    }
    catalog_files_match_free(&match);
    return same;
}

static bool all_match(const char *text, const expected_match *expected, size_t count) {
    document_node *files = parse_files(text);
    bool all = files != NULL;
    for (size_t index = 0; all && index < count; index++) {
        all = matches_as_expected(files, &expected[index]) && all;
    }
    document_free(files);
    return all;
}

UTEST(catalog_files, a_folder_matches_everything_below_it) {
    const expected_match expected[] = {
        { "snippets/a.json", CATALOG_FILE_SETTINGS, "snippets/", "snippets/", false },
        { "snippets/deep/b.json", CATALOG_FILE_SETTINGS, "snippets/", "snippets/", false },
        { "snippets/", CATALOG_FILE_SETTINGS, "snippets/", "snippets/", false },
        { "snippets", CATALOG_FILE_NONE, NULL, NULL, false },
        { "snippetsx/a.json", CATALOG_FILE_NONE, NULL, NULL, false },
    };
    ASSERT_TRUE(all_match("settings = [\"snippets/\"]\n", expected, COUNT_OF(expected)));
}

UTEST(catalog_files, a_file_pattern_matches_only_that_path) {
    const expected_match expected[] = {
        { "settings.json", CATALOG_FILE_SETTINGS, "settings.json", "settings.json", false },
        { "settings.json/deeper", CATALOG_FILE_NONE, NULL, NULL, false },
        { "User/settings.json", CATALOG_FILE_NONE, NULL, NULL, false },
        { "settings.jsonx", CATALOG_FILE_NONE, NULL, NULL, false },
    };
    ASSERT_TRUE(all_match("settings = [\"settings.json\"]\n", expected, COUNT_OF(expected)));
}

UTEST(catalog_files, a_star_matches_one_segment_and_names_it) {
    const expected_match expected[] = {
        { "IntelliJIdea2025.2/options/x.xml", CATALOG_FILE_SETTINGS, "*/", "IntelliJIdea2025.2/", false },
        { "PyCharm2025.1/a", CATALOG_FILE_SETTINGS, "*/", "PyCharm2025.1/", false },
        { "toolbox.log", CATALOG_FILE_NONE, NULL, NULL, false },
        { "Idea/keymaps/vim.xml", CATALOG_FILE_BACKUP, "*/keymaps/vim.xml", "Idea/keymaps/vim.xml", false },
    };
    ASSERT_TRUE(all_match("settings = [\"*/\"]\nbackup = [\"*/keymaps/vim.xml\"]\n", expected, COUNT_OF(expected)));
}

UTEST(catalog_files, the_most_specific_pattern_carves_out_of_a_wider_one) {
    const expected_match expected[] = {
        { "IntelliJIdea2025.2/options/x.xml", CATALOG_FILE_SETTINGS, "*/", "IntelliJIdea2025.2/", false },
        { "IntelliJIdea2025.2/plugins/vim/lib.jar", CATALOG_FILE_LOCAL, "*/plugins/", "IntelliJIdea2025.2/plugins/",
          false },
        { "IntelliJIdea2025.2/plugins/", CATALOG_FILE_LOCAL, "*/plugins/", "IntelliJIdea2025.2/plugins/", false },
        { "cache/a", CATALOG_FILE_BACKUP, "cache/", "cache/", false },
    };
    ASSERT_TRUE(all_match("settings = [\"*/\"]\nlocal = [\"*/plugins/\"]\nbackup = [\"cache/\"]\n", expected,
                          COUNT_OF(expected)));
}

UTEST(catalog_files, the_dot_matches_everything_and_yields_to_any_other_pattern) {
    const expected_match expected[] = {
        { "saves/one.sav", CATALOG_FILE_PORTABLE, ".", ".", false },
        { "top.txt", CATALOG_FILE_PORTABLE, ".", ".", false },
        { "assets/big.pak", CATALOG_FILE_LOCAL, "assets/", "assets/", false },
    };
    ASSERT_TRUE(all_match("portable = [\".\"]\nlocal = [\"assets/\"]\n", expected, COUNT_OF(expected)));
}

UTEST(catalog_files, a_setting_also_listed_as_encrypted_is_encrypted) {
    const expected_match expected[] = {
        { "auth.json", CATALOG_FILE_SETTINGS, "auth.json", "auth.json", true },
        { "settings.json", CATALOG_FILE_SETTINGS, "settings.json", "settings.json", false },
        { "keys/id", CATALOG_FILE_SETTINGS, "keys/", "keys/", true },
    };
    ASSERT_TRUE(all_match("settings = [\"auth.json\", \"settings.json\", \"keys/\"]\n"
                          "encrypted = [\"auth.json\", \"keys/\"]\n",
                          expected, COUNT_OF(expected)));
}

UTEST(catalog_files, nothing_matches_without_a_pattern_for_the_path) {
    const expected_match expected[] = { { "other.json", CATALOG_FILE_NONE, NULL, NULL, false } };
    ASSERT_TRUE(all_match("settings = [\"settings.json\"]\nown_sync = false\n", expected, COUNT_OF(expected)));
    catalog_file_match match = catalog_files_classify(NULL, "settings.json");
    ASSERT_EQ(CATALOG_FILE_NONE, match.file_class);
    ASSERT_TRUE(match.instance == NULL);
    catalog_files_match_free(&match);
}

UTEST(catalog_files, every_class_has_its_catalog_name) {
    ASSERT_STREQ("settings", catalog_files_class_name(CATALOG_FILE_SETTINGS));
    ASSERT_STREQ("portable", catalog_files_class_name(CATALOG_FILE_PORTABLE));
    ASSERT_STREQ("backup", catalog_files_class_name(CATALOG_FILE_BACKUP));
    ASSERT_STREQ("local", catalog_files_class_name(CATALOG_FILE_LOCAL));
    ASSERT_STREQ("none", catalog_files_class_name(CATALOG_FILE_NONE));
}
