#ifndef DEEPSEEK_RESPONSE_H
#define DEEPSEEK_RESPONSE_H

#include <cjson/cJSON.h>

cJSON *validate_response(cJSON *response);
void extract_response(cJSON *output, char **reasoning, char **content);
void print_json_summary(cJSON *response, const char *reasoning,
                        const char *content);

#endif
