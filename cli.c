#include "cli.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

void print_usage(FILE *out)
{
    fputs(
        "Usage: deepseek [options] <prompt>\n"
        "       deepseek [options] --prompt-file <file>\n"
        "\n"
        "Options:\n"
        "  --system-prompt <text>        set the system prompt\n"
        "  --system-prompt-file <file>   read the system prompt from a file (- for stdin)\n"
        "  --prompt-file <file>          read the prompt from a file (- for stdin)\n"
        "  --json                        print metadata, message and usage as JSON\n"
        "  --thinking                    enable thinking; reasoning is written to stderr\n"
        "  --temperature <value>         set the sampling temperature (0 to 2)\n"
        "  --json-output                 request JSON output from the model\n"
        "  --baseUrl <url>               override the API base URL\n"
        "  --model <model>               override the model\n"
        "  -h, --help                    show this help\n",
        out);
}

static char *option_text(int argc, char **argv, int *index, const char *arg,
                         const char *name)
{
    const char *eq = strchr(arg, '=');
    const char *value;

    if (eq) {
        value = eq + 1;
    } else {
        if (*index + 1 >= argc)
            usage_error("option %s requires a value", name);
        value = argv[++(*index)];
    }
    if (!*value)
        usage_error("option %s requires a value", name);
    return xstrdup(value);
}

void parse_args(int argc, char **argv, Options *options)
{
    char **positionals = calloc((size_t)argc, sizeof(char *));
    int positional_count = 0;
    int options_done = 0;
    int i;

    if (!positionals)
        die("out of memory");
    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const char *eq;
        size_t name_len;

        if (!options_done && strcmp(arg, "--") == 0) {
            options_done = 1;
            continue;
        }
        if (options_done || arg[0] != '-' || arg[1] == '\0') {
            positionals[positional_count++] = argv[i];
            continue;
        }
        eq = strchr(arg, '=');
        name_len = eq ? (size_t)(eq - arg) : strlen(arg);
#define IS_OPTION(name) \
    (name_len == sizeof(name) - 1 && strncmp(arg, name, name_len) == 0)
        if (IS_OPTION("-h") || IS_OPTION("--help")) {
            print_usage(stdout);
            exit(0);
        } else if (IS_OPTION("--system-prompt")) {
            char *value = option_text(argc, argv, &i, arg, "--system-prompt");

            free(options->system_prompt);
            options->system_prompt = value;
        } else if (IS_OPTION("--system-prompt-file")) {
            char *value = option_text(argc, argv, &i, arg,
                                      "--system-prompt-file");

            free(options->system_prompt_file);
            options->system_prompt_file = value;
        } else if (IS_OPTION("--prompt-file")) {
            char *value = option_text(argc, argv, &i, arg, "--prompt-file");

            free(options->prompt_file);
            options->prompt_file = value;
        } else if (IS_OPTION("--json")) {
            if (eq)
                usage_error("option --json does not take a value");
            options->json = 1;
        } else if (IS_OPTION("--thinking")) {
            if (eq)
                usage_error("option --thinking does not take a value");
            options->thinking = 1;
        } else if (IS_OPTION("--temperature")) {
            char *value = option_text(argc, argv, &i, arg, "--temperature");
            char *end = NULL;
            double temperature;

            errno = 0;
            temperature = strtod(value, &end);
            if (errno != 0 || !end || *end != '\0' ||
                !(temperature >= 0.0 && temperature <= 2.0))
                usage_error("invalid temperature: %s", value);
            options->temperature = temperature;
            options->temperature_set = 1;
            free(value);
        } else if (IS_OPTION("--json-output")) {
            if (eq)
                usage_error("option --json-output does not take a value");
            options->json_output = 1;
        } else if (IS_OPTION("--baseUrl")) {
            char *value = option_text(argc, argv, &i, arg, "--baseUrl");

            free(options->base_url);
            options->base_url = value;
        } else if (IS_OPTION("--model")) {
            char *value = option_text(argc, argv, &i, arg, "--model");

            free(options->model);
            options->model = value;
        } else {
            usage_error("unknown option: %.*s", (int)name_len, arg);
        }
#undef IS_OPTION
    }
    if (positional_count > 0) {
        size_t total = 1;
        size_t offset = 0;
        int j;

        for (j = 0; j < positional_count; j++) {
            total += strlen(positionals[j]);
            if (j > 0)
                total++;
        }
        options->prompt = malloc(total);
        if (!options->prompt)
            die("out of memory");
        for (j = 0; j < positional_count; j++) {
            size_t n = strlen(positionals[j]);

            if (j > 0)
                options->prompt[offset++] = ' ';
            memcpy(options->prompt + offset, positionals[j], n);
            offset += n;
        }
        options->prompt[offset] = '\0';
    }
    free(positionals);

    if (options->prompt && options->prompt_file)
        usage_error("--prompt-file and prompt are mutually exclusive");
    if (!options->prompt && !options->prompt_file)
        usage_error("prompt required");
    if (options->system_prompt && options->system_prompt_file)
        usage_error("--system-prompt and --system-prompt-file are mutually exclusive");
    if (options->json && options->json_output)
        usage_error("--json and --json-output are mutually exclusive");
    if (options->prompt_file && strcmp(options->prompt_file, "-") == 0 &&
        options->system_prompt_file &&
        strcmp(options->system_prompt_file, "-") == 0)
        usage_error("prompt and system prompt cannot both read from stdin");
    if (options->base_url && !has_http_prefix(options->base_url))
        usage_error("invalid API base URL: %s", options->base_url);
}

void free_options(Options *options)
{
    free(options->prompt);
    free(options->prompt_file);
    free(options->system_prompt);
    free(options->system_prompt_file);
    free(options->base_url);
    free(options->model);
}
