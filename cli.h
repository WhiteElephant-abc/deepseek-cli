#ifndef DEEPSEEK_CLI_H
#define DEEPSEEK_CLI_H

#include <stdio.h>

typedef struct {
    char *prompt;
    char *prompt_file;
    char *system_prompt;
    char *system_prompt_file;
    int json;
    int json_output;
    int thinking;
    int temperature_set;
    double temperature;
    char *base_url;
    char *model;
} Options;

void print_usage(FILE *out);
void parse_args(int argc, char **argv, Options *options);
void free_options(Options *options);

#endif
