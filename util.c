#define _POSIX_C_SOURCE 200809L

#include "util.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define RESPONSES_SUFFIX "/responses"

static void buffer_reserve(Buffer *buffer, size_t need)
{
    size_t cap;
    char *data;

    if (need <= buffer->cap)
        return;
    cap = buffer->cap ? buffer->cap : 4096;
    while (cap < need) {
        if (cap > SIZE_MAX / 2)
            die("out of memory");
        cap *= 2;
    }
    data = realloc(buffer->data, cap);
    if (!data)
        die("out of memory");
    buffer->data = data;
    buffer->cap = cap;
}

_Noreturn void die(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    fputs("deepseek: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

_Noreturn void usage_error(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    fputs("deepseek: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    fputs("Try 'deepseek --help' for more information.\n", stderr);
    exit(2);
}

char *xstrdup(const char *text)
{
    char *result = strdup(text);

    if (!result)
        die("out of memory");
    return result;
}

void buffer_append(Buffer *buffer, const char *text, size_t len)
{
    buffer_reserve(buffer, buffer->len + len + 1);
    memcpy(buffer->data + buffer->len, text, len);
    buffer->len += len;
    buffer->data[buffer->len] = '\0';
}

char *buffer_take(Buffer *buffer)
{
    char *result;

    if (!buffer->data)
        return xstrdup("");
    result = buffer->data;
    buffer->data = NULL;
    buffer->len = 0;
    buffer->cap = 0;
    return result;
}

char *read_stream(FILE *file, const char *name)
{
    Buffer buffer = {0};
    char chunk[8192];

    for (;;) {
        size_t n = fread(chunk, 1, sizeof(chunk), file);

        if (n > 0)
            buffer_append(&buffer, chunk, n);
        if (n < sizeof(chunk)) {
            if (ferror(file))
                die("cannot read %s: %s", name, strerror(errno));
            break;
        }
    }
    return buffer_take(&buffer);
}

char *read_path(const char *path)
{
    FILE *file;
    char *text;

    if (strcmp(path, "-") == 0)
        return read_stream(stdin, "stdin");
    file = fopen(path, "rb");
    if (!file)
        die("cannot open %s: %s", path, strerror(errno));
    text = read_stream(file, path);
    if (fclose(file) != 0)
        die("cannot close %s: %s", path, strerror(errno));
    return text;
}

char *read_file(const char *path)
{
    FILE *file = fopen(path, "rb");
    char *text;

    if (!file)
        die("cannot open %s: %s", path, strerror(errno));
    text = read_stream(file, path);
    if (fclose(file) != 0)
        die("cannot close %s: %s", path, strerror(errno));
    return text;
}

char *trim_in_place(char *text)
{
    size_t len;

    while (isspace((unsigned char)*text))
        text++;
    len = strlen(text);
    while (len > 0 && isspace((unsigned char)text[len - 1]))
        text[--len] = '\0';
    return text;
}

int has_http_prefix(const char *text)
{
    return strncasecmp(text, "http://", 7) == 0 ||
           strncasecmp(text, "https://", 8) == 0;
}

char *normalize_endpoint(const char *endpoint)
{
    size_t len = strlen(endpoint);
    size_t suffix_len = strlen(RESPONSES_SUFFIX);
    int append;
    char *result;

    while (len > 0 && endpoint[len - 1] == '/')
        len--;
    append = len < suffix_len ||
             memcmp(endpoint + len - suffix_len, RESPONSES_SUFFIX,
                    suffix_len) != 0;
    result = malloc(len + (append ? suffix_len : 0) + 1);
    if (!result)
        die("out of memory");
    memcpy(result, endpoint, len);
    if (append)
        memcpy(result + len, RESPONSES_SUFFIX, suffix_len);
    result[len + (append ? suffix_len : 0)] = '\0';
    return result;
}

char *json_string_dup(cJSON *object, const char *key)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);

    if (!cJSON_IsString(item) || !item->valuestring)
        return NULL;
    return xstrdup(item->valuestring);
}

const char *json_string(cJSON *object, const char *key)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);

    if (!cJSON_IsString(item))
        return NULL;
    return item->valuestring;
}

double json_number(cJSON *object, const char *key)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);

    if (!cJSON_IsNumber(item))
        return 0.0;
    return item->valuedouble;
}

void print_text(const char *text, FILE *out)
{
    size_t len;

    if (!text || !*text)
        return;
    fputs(text, out);
    len = strlen(text);
    if (text[len - 1] != '\n')
        fputc('\n', out);
}
