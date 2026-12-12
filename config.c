#define _POSIX_C_SOURCE 200809L

#include "config.h"

#include <cjson/cJSON.h>
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>

#include "util.h"

#define CONFIG_RELATIVE "/.config/deepseek-cli/config.json"

static char *config_path(void)
{
    const char *home = getenv("HOME");
    size_t len;
    char *path;

    if (!home || !*home) {
        struct passwd *pw = getpwuid(getuid());

        if (!pw || !pw->pw_dir || !*pw->pw_dir)
            die("cannot determine home directory");
        home = pw->pw_dir;
    }
    len = strlen(home) + strlen(CONFIG_RELATIVE) + 1;
    path = malloc(len);
    if (!path)
        die("out of memory");
    snprintf(path, len, "%s%s", home, CONFIG_RELATIVE);
    return path;
}

static void mkdir_p(char *path)
{
    char *p;

    for (p = path + 1; *p; p++) {
        if (*p != '/')
            continue;
        *p = '\0';
        if (mkdir(path, 0700) != 0 && errno != EEXIST)
            die("cannot create %s: %s", path, strerror(errno));
        *p = '/';
    }
    if (mkdir(path, 0700) != 0 && errno != EEXIST)
        die("cannot create %s: %s", path, strerror(errno));
}

static void ensure_parent_dir(char *path)
{
    char *slash = strrchr(path, '/');

    if (!slash)
        return;
    *slash = '\0';
    mkdir_p(path);
    *slash = '/';
}

static char *prompt_value(FILE *tty, const char *name, const char *fallback,
                          int secret)
{
    int fd = fileno(tty);
    struct termios old_settings;
    struct termios new_settings;
    int echo_off = 0;
    char *line = NULL;
    size_t cap = 0;

    if (secret && tcgetattr(fd, &old_settings) == 0) {
        new_settings = old_settings;
        new_settings.c_lflag &= ~(tcflag_t)(ECHO | ECHONL);
        if (tcsetattr(fd, TCSANOW, &new_settings) == 0)
            echo_off = 1;
    }
    for (;;) {
        ssize_t n;
        char *value;

        if (fallback)
            fprintf(tty, "%s [%s]: ", name, fallback);
        else
            fprintf(tty, "%s: ", name);
        fflush(tty);
        n = getline(&line, &cap, tty);
        if (echo_off)
            fputc('\n', tty);
        if (n < 0) {
            if (echo_off)
                tcsetattr(fd, TCSANOW, &old_settings);
            free(line);
            die("configuration cancelled");
        }
        value = trim_in_place(line);
        if (!secret && !*value && fallback)
            value = (char *)fallback;
        if (*value) {
            char *result = strdup(value);

            if (!result) {
                if (echo_off)
                    tcsetattr(fd, TCSANOW, &old_settings);
                free(line);
                die("out of memory");
            }
            free(line);
            if (echo_off)
                tcsetattr(fd, TCSANOW, &old_settings);
            return result;
        }
        free(line);
        line = NULL;
        cap = 0;
        if (!secret) {
            if (echo_off)
                tcsetattr(fd, TCSANOW, &old_settings);
            die("configuration cancelled");
        }
    }
}

static void write_config(const char *path, const Config *config)
{
    cJSON *root = cJSON_CreateObject();
    char *text;
    char *path_copy;
    int fd;
    size_t len;
    size_t offset = 0;

    if (!root)
        die("out of memory");
    if (!cJSON_AddStringToObject(root, "baseUrl", config->base_url) ||
        !cJSON_AddStringToObject(root, "model", config->model) ||
        !cJSON_AddStringToObject(root, "apiKey", config->api_key)) {
        cJSON_Delete(root);
        die("out of memory");
    }
    text = cJSON_Print(root);
    cJSON_Delete(root);
    if (!text)
        die("out of memory");

    path_copy = xstrdup(path);
    ensure_parent_dir(path_copy);
    free(path_copy);

    fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0)
        die("cannot write %s: %s", path, strerror(errno));
    len = strlen(text);
    while (offset < len) {
        ssize_t n = write(fd, text + offset, len - offset);

        if (n < 0) {
            if (errno == EINTR)
                continue;
            close(fd);
            free(text);
            die("cannot write %s: %s", path, strerror(errno));
        }
        if (n == 0) {
            close(fd);
            free(text);
            die("cannot write %s", path);
        }
        offset += (size_t)n;
    }
    if (write(fd, "\n", 1) != 1) {
        close(fd);
        free(text);
        die("cannot write %s: %s", path, strerror(errno));
    }
    if (close(fd) != 0) {
        free(text);
        die("cannot write %s: %s", path, strerror(errno));
    }
    free(text);
}

static void load_config(Config *config, const char *path)
{
    char *text = read_file(path);
    cJSON *root = cJSON_Parse(text);

    free(text);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        die("invalid config: %s", path);
    }
    config->base_url = json_string_dup(root, "baseUrl");
    config->model = json_string_dup(root, "model");
    config->api_key = json_string_dup(root, "apiKey");
    cJSON_Delete(root);
    if (!config->base_url || !config->model || !config->api_key)
        die("invalid config: %s", path);
    if (!*config->base_url || !*config->model || !*config->api_key)
        die("invalid config: %s", path);
    if (!has_http_prefix(config->base_url))
        die("invalid config: %s", path);
    if (strpbrk(config->api_key, "\r\n"))
        die("invalid config: %s", path);
}

static void init_config(Config *config, const char *path)
{
    FILE *tty = fopen("/dev/tty", "r+");
    char *base_url;
    char *model;
    char *api_key;

    if (!tty)
        die("configuration required; run deepseek in a terminal");
    for (;;) {
        base_url = prompt_value(tty, "API base URL", DEFAULT_ENDPOINT, 0);
        if (has_http_prefix(base_url))
            break;
        fprintf(tty, "Invalid URL, expected http:// or https://.\n");
        free(base_url);
    }
    model = prompt_value(tty, "Model", DEFAULT_MODEL, 0);
    api_key = prompt_value(tty, "API key", NULL, 1);
    fclose(tty);
    config->base_url = base_url;
    config->model = model;
    config->api_key = api_key;
    write_config(path, config);
    fprintf(stderr, "Saved configuration to %s\n", path);
}

void ensure_config(Config *config)
{
    char *path = config_path();
    struct stat st;

    if (stat(path, &st) == 0)
        load_config(config, path);
    else if (errno == ENOENT)
        init_config(config, path);
    else
        die("cannot access %s: %s", path, strerror(errno));
    free(path);
}

void free_config(Config *config)
{
    free(config->base_url);
    free(config->model);
    free(config->api_key);
    config->base_url = NULL;
    config->model = NULL;
    config->api_key = NULL;
}
