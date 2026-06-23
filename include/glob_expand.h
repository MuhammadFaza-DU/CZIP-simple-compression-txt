#pragma once

#include <stddef.h>

typedef struct {
    char **items;
    size_t len;
    size_t cap;
} StringList;

int string_list_push(StringList *list, const char *s);
void string_list_free(StringList *list);

int glob_expand_args(const char **args, size_t arg_count, StringList *out);
