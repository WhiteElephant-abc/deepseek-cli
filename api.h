#ifndef DEEPSEEK_API_H
#define DEEPSEEK_API_H

typedef struct {
    int thinking;
    int json_output;
    int temperature_set;
    double temperature;
} RequestOptions;

char *build_request(const char *model, const char *prompt,
                    const char *system_prompt, const RequestOptions *options);
char *api_request(const char *endpoint, const char *api_key,
                  const char *body, long *status);
void die_http_error(long status, const char *body);

#endif
