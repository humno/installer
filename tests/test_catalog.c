#include "catalog.h"
#include "text.h"
#include "utest.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIRECTORY(path) _mkdir(path)
#define REMOVE_DIRECTORY(path) _rmdir(path)
#else
#include <unistd.h>
#define MAKE_DIRECTORY(path) mkdir(path, 0755)
#define REMOVE_DIRECTORY(path) rmdir(path)
#endif

#define CATALOG HUMNO_TEST_FIXTURES "/catalog"
#define DATA HUMNO_TEST_FIXTURES "/data"

UTEST(catalog, loads_every_kind_and_the_overlay) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_TRUE(catalog_load(CATALOG, DATA, &loaded, &errors));
    ASSERT_EQ((size_t)0, errors.count);
    ASSERT_EQ((size_t)10, loaded.apps.count);
    ASSERT_EQ((size_t)2, loaded.distros.count);
    ASSERT_EQ((size_t)1, loaded.window_managers.count);
    ASSERT_EQ((size_t)1, loaded.bootloaders.count);
    catalog_free(&loaded);
}

UTEST(catalog, an_overlay_entry_replaces_the_catalog_entry) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_TRUE(catalog_load(CATALOG, DATA, &loaded, &errors));
    const catalog_entry *firefox = catalog_find(&loaded.apps, "firefox");
    ASSERT_TRUE(firefox->overridden);
    ASSERT_TRUE(text_ends_with(firefox->origin, "firefox.toml"));
    const document_node *packages = document_get(catalog_app_recipe(firefox, "arch"), "packages");
    ASSERT_STREQ("firefox-i18n-de", packages->children[1]->string_value);
    ASSERT_TRUE(catalog_app_recipe(firefox, "debian") == NULL);
    ASSERT_FALSE(catalog_find(&loaded.apps, "local-tool")->overridden);
    catalog_free(&loaded);
}

UTEST(catalog, without_data_only_the_catalog_loads) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_TRUE(catalog_load(CATALOG, NULL, &loaded, &errors));
    ASSERT_EQ((size_t)9, loaded.apps.count);
    const catalog_entry *firefox = catalog_find(&loaded.apps, "firefox");
    ASSERT_FALSE(firefox->overridden);
    ASSERT_TRUE(text_ends_with(firefox->origin, "firefox.toml"));
    ASSERT_TRUE(text_ends_with(catalog_find(&loaded.apps, "git")->origin, "git.json"));
    ASSERT_TRUE(catalog_find(&loaded.apps, "local-tool") == NULL);
    catalog_free(&loaded);
}

UTEST(catalog, a_curated_entry_replaces_the_generated_one) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_TRUE(catalog_load(CATALOG, NULL, &loaded, &errors));
    const catalog_entry *steam = catalog_find(&loaded.apps, "steam");
    ASSERT_TRUE(text_ends_with(steam->origin, "steam.toml"));
    ASSERT_FALSE(steam->overridden);
    const document_node *winget = document_get(catalog_app_recipe(steam, "windows"), "winget");
    ASSERT_STREQ("Valve.Steam", winget->children[0]->string_value);
    ASSERT_STREQ("~/.local/share/Steam", document_get(document_get(steam->node, "locations"), "linux")->string_value);
    ASSERT_TRUE(catalog_app_recipe(steam, "arch") != NULL);
    catalog_free(&loaded);
}

UTEST(catalog, the_overlay_replaces_a_curated_entry_too) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_TRUE(catalog_load(CATALOG, DATA, &loaded, &errors));
    const catalog_entry *firefox = catalog_find(&loaded.apps, "firefox");
    ASSERT_TRUE(firefox->overridden);
    ASSERT_TRUE(document_get(firefox->node, "files") == NULL);
    catalog_free(&loaded);
}

UTEST(catalog, recipe_lookup_by_distro) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_TRUE(catalog_load(CATALOG, NULL, &loaded, &errors));
    const catalog_entry *synaptic = catalog_find(&loaded.apps, "synaptic");
    ASSERT_TRUE(catalog_app_recipe(catalog_find(&loaded.apps, "steam"), "arch") != NULL);
    ASSERT_TRUE(catalog_app_recipe(synaptic, "arch") == NULL);
    ASSERT_TRUE(catalog_app_recipe(synaptic, "debian") != NULL);
    ASSERT_STREQ("Synaptic", synaptic->name);
    catalog_free(&loaded);
}

UTEST(catalog, every_broken_entry_is_reported) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_FALSE(catalog_load(HUMNO_TEST_FIXTURES "/broken/catalog", NULL, &loaded, &errors));
    ASSERT_TRUE(error_list_mentions(&errors, "the file is named 'wrong-name' but its id is 'other-name'"));
    ASSERT_TRUE(error_list_mentions(&errors, "no-install.json: missing required key 'install'"));
    ASSERT_TRUE(error_list_mentions(&errors, "install.arch.pakages: unknown key"));
    ASSERT_TRUE(error_list_mentions(&errors, "'Upper' is not a valid id"));
    ASSERT_TRUE(error_list_mentions(&errors, "install.gentoo: no distro 'gentoo' in the catalog"));
    ASSERT_TRUE(error_list_mentions(&errors, "required_apps[0]: unknown app 'sway'"));
    ASSERT_TRUE(catalog_find(&loaded.apps, "git") != NULL);
    catalog_free(&loaded);
    error_list_free(&errors);
}

UTEST(catalog, every_broken_app_data_rule_is_reported) {
    const char *const expected[] = {
        "replaces the generated 'git' as a whole",
        "locations.windows: 'C:/Users/someone/App' must start with %APPDATA%, %LOCALAPPDATA% or %USERPROFILE%",
        "locations.linux: '/home/someone/.app' must start with ~",
        "locations.flatpak: '~/.config/app' must start with ~/.var/app/",
        "locations.macos: '~\\Library\\App' uses a backslash",
        "locations.beos: unknown key",
        "files.settings[0]: '../outside' must be a path inside the location",
        "files.local[0]: '/var/cache/app' must be a path inside the location",
        "files.portable[0]: 'shared/' is listed in more than one class",
        "files.encrypted[0]: 'secret.key' is not in settings",
        "files.cache: unknown key",
        "files.portable: the app syncs itself (own_sync), so only local may be listed",
        "files: lists paths but the app has no locations they are inside of",
        "install.windows.choco: unknown key",
        "unverified[0]: 'locations.macos' names no key of this entry",
        "sources[0]: must be a string, found integer",
        "notes: must be a string, found integer",
        "unverified[0]: must be a string, found integer",
        "locations: must be a table, found string",
        "files: must be a table, found array",
        "install.windows: must be a table, found string",
        "locations.linux: '~user/app' must start with ~",
        "locations.windows: '%APPDATA%x/app' must start with %APPDATA%",
        "files.settings[0]: './a' must be a path inside the location",
        "files.settings[1]: 'b//c' must be a path inside the location",
        "files.settings[2]: 'd/../e' must be a path inside the location",
        "empty-tables.toml:4: install: names no platform",
        "locations: names no location",
        "config.files[0].path: '~/.config/owner/settings.json' is a setting of this app (locations.linux): "
        "the setup tool owns it through chezmoi",
        "config.files[1].path: '~/.var/app/org.owner/config/owner/snippets/a.json' is a setting of this app "
        "(locations.flatpak)",
        "files.portable[1]: '*/profiles/' must be a folder ('.' or ending in '/') without '*'",
        "files.portable[0]: 'save.dat' must be a folder ('.' or ending in '/') without '*'",
        "files.backup[0]: '*/db/' must be a folder",
        "bad-carried.toml:11: files.portable: lists paths, so files.priority is required",
        "files.priority: 101 is not a priority from 0 to 100",
        "files.priority: only portable paths have a priority, and none is listed",
        "files.priority: must be an integer, found string",
    };
    const char *const accepted[] = { "'keep/' must", "'.' must", "'worlds/' must", "'db/' must", "unverified[1]",
                                     "config.files[2]", "config.files[3]" };
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_FALSE(catalog_load(HUMNO_TEST_FIXTURES "/broken/catalog", NULL, &loaded, &errors));
    for (size_t index = 0; index < COUNT_OF(expected); index++) {
        if (!error_list_mentions(&errors, expected[index])) {
            printf("not reported: %s\n", expected[index]);
        }
        EXPECT_TRUE(error_list_mentions(&errors, expected[index]));
    }
    for (size_t index = 0; index < COUNT_OF(accepted); index++) {
        EXPECT_FALSE(error_list_mentions(&errors, accepted[index]));
    }
    ASSERT_TRUE(text_ends_with(catalog_find(&loaded.apps, "git")->origin, "git.json"));
    catalog_free(&loaded);
    error_list_free(&errors);
}

UTEST(catalog, a_partial_overlay_says_it_replaces_the_whole_entry) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_FALSE(catalog_load(CATALOG, HUMNO_TEST_FIXTURES "/broken/data", &loaded, &errors));
    ASSERT_TRUE(error_list_mentions(&errors, "replaces the catalog's 'git' as a whole"));
    catalog_free(&loaded);
    error_list_free(&errors);
}

UTEST(catalog, a_catalog_that_is_not_checked_out_says_how_to_fix_it) {
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    ASSERT_FALSE(catalog_load(HUMNO_TEST_FIXTURES "/empty-root/catalog", NULL, &loaded, &errors));
    ASSERT_TRUE(error_list_mentions(&errors, "git submodule update --init"));
    ASSERT_FALSE(error_list_mentions(&errors, "no entries"));
    catalog_free(&loaded);
    error_list_free(&errors);
}

UTEST(catalog, a_really_empty_catalog_folder_says_how_to_fix_it) {
    const char *empty_directory = "humno-test-empty-catalog";
    REMOVE_DIRECTORY(empty_directory);
    ASSERT_EQ(0, MAKE_DIRECTORY(empty_directory));
    catalog loaded;
    error_list errors;
    error_list_init(&errors);
    bool loaded_ok = catalog_load(empty_directory, empty_directory, &loaded, &errors);
    bool says_how_to_fix = error_list_mentions(&errors, "git submodule update --init");
    catalog_free(&loaded);
    error_list_free(&errors);
    REMOVE_DIRECTORY(empty_directory);
    ASSERT_FALSE(loaded_ok);
    ASSERT_TRUE(says_how_to_fix);
}
