#ifndef DEEPSEEK_UTIL_H
#define DEEPSEEK_UTIL_H

#include <cjson/cJSON.h>
#include <stddef.h>
#include <stdio.h>

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} Buffer;

_Noreturn void die(const char *fmt, ...);
_Noreturn void usage_error(const char *fmt, ...);
char *xstrdup(const char *text);
void buffer_append(Buffer *buffer, const char *text, size_t len);
char *buffer_take(Buffer *buffer);
char *read_stream(FILE *file, const char *name);
char *read_path(const char *path);
char *read_file(const char *path);
char *trim_in_place(char *text);
int has_http_prefix(const char *text);
char *normalize_endpoint(const char *endpoint);
char *json_string_dup(cJSON *object, const char *key);
const char *json_string(cJSON *object, const char *key);
double json_number(cJSON *object, const char *key);
void print_text(const char *text, FILE *out);

#endif
