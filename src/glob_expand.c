#include "glob_expand.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <glob.h>
#endif

static char *sl_strdup(const char *s) {
    size_t n = strlen(s);
    char *p = (char *)malloc(n + 1);
    if (!p) return NULL;
    memcpy(p, s, n + 1);
    return p;
}

int string_list_push(StringList *list, const char *s) {
    if (!list || !s) return 0;
    if (list->len == list->cap) {
        size_t new_cap = list->cap ? list->cap * 2 : 8;
        char **new_items = (char **)realloc(list->items, new_cap * sizeof(char *));
        if (!new_items) return 0;
        list->items = new_items;
        list->cap = new_cap;
    }
    char *dup = sl_strdup(s);
    if (!dup) return 0;
    list->items[list->len++] = dup;
    return 1;
}

void string_list_free(StringList *list) {
    if (!list) return;
    for (size_t i = 0; i < list->len; i++) free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->len = 0;
    list->cap = 0;
}

static int has_wildcards(const char *s) {
    for (; s && *s; s++) {
        if (*s == '*' || *s == '?' || *s == '[') return 1;
    }
    return 0;
}

#ifdef _WIN32
static int win_expand_one(const char *pattern, StringList *out) {
    WIN32_FIND_DATAA ffd;
    HANDLE h = FindFirstFileA(pattern, &ffd);
    if (h == INVALID_HANDLE_VALUE) return string_list_push(out, pattern);

    char dir[1024];
    const char *last_sep = NULL;
    for (const char *p = pattern; *p; p++) {
        if (*p == '\\' || *p == '/') last_sep = p;
    }
    if (last_sep) {
        size_t n = (size_t)(last_sep - pattern + 1);
        if (n >= sizeof(dir)) {
            FindClose(h);
            return 0;
        }
        memcpy(dir, pattern, n);
        dir[n] = '\0';
    } else {
        dir[0] = '\0';
    }

    int ok = 1;
    do {
        if (strcmp(ffd.cFileName, ".") == 0 || strcmp(ffd.cFileName, "..") == 0) continue;
        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char full[2048];
        if (dir[0]) {
            if (snprintf(full, sizeof(full), "%s%s", dir, ffd.cFileName) < 0) {
                ok = 0;
                break;
            }
        } else {
            if (snprintf(full, sizeof(full), "%s", ffd.cFileName) < 0) {
                ok = 0;
                break;
            }
        }
        if (!string_list_push(out, full)) {
            ok = 0;
            break;
        }
    } while (FindNextFileA(h, &ffd));

    FindClose(h);
    if (!ok) return 0;
    if (out->len == 0) return string_list_push(out, pattern);
    return 1;
}
#endif

int glob_expand_args(const char **args, size_t arg_count, StringList *out) {
    if (!out) return 0;
    for (size_t i = 0; i < arg_count; i++) {
        const char *a = args[i];
        if (!a) continue;
        if (!has_wildcards(a)) {
            if (!string_list_push(out, a)) return 0;
            continue;
        }

#ifdef _WIN32
        if (!win_expand_one(a, out)) return 0;
#else
        glob_t g;
        int rc = glob(a, 0, NULL, &g);
        if (rc != 0 || g.gl_pathc == 0) {
            globfree(&g);
            if (!string_list_push(out, a)) return 0;
            continue;
        }
        for (size_t j = 0; j < g.gl_pathc; j++) {
            if (!string_list_push(out, g.gl_pathv[j])) {
                globfree(&g);
                return 0;
            }
        }
        globfree(&g);
#endif
    }
    return 1;
}
