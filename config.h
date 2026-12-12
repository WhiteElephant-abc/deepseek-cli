#ifndef DEEPSEEK_CONFIG_H
#define DEEPSEEK_CONFIG_H

#define DEFAULT_ENDPOINT "https://api.deepseek.com/responses"
#define DEFAULT_MODEL "deepseek-flash"

typedef struct {
    char *base_url;
    char *model;
    char *api_key;
} Config;

void ensure_config(Config *config);
void free_config(Config *config);

#endif
