#include <cjson/cJSON.h>
#include <stdlib.h>

#include "api.h"
#include "cli.h"
#include "config.h"
#include "response.h"
#include "util.h"

int main(int argc, char **argv)
{
    Options options = {0};
    Config config = {0};
    RequestOptions request_options;
    char *prompt;
    char *system_prompt = NULL;
    char *endpoint;
    char *request_body;
    char *response_text;
    cJSON *response;
    cJSON *output;
    const char *model;
    long status = 0;
    char *reasoning;
    char *content;

    parse_args(argc, argv, &options);

    if (options.prompt)
        prompt = xstrdup(options.prompt);
    else
        prompt = read_path(options.prompt_file);
    if (!*prompt)
        die("prompt is empty");

    if (options.system_prompt)
        system_prompt = xstrdup(options.system_prompt);
    else if (options.system_prompt_file)
        system_prompt = read_path(options.system_prompt_file);

    ensure_config(&config);
    model = options.model ? options.model : config.model;
    endpoint = normalize_endpoint(options.base_url ? options.base_url
                                                    : config.base_url);

    request_options.thinking = options.thinking;
    request_options.json_output = options.json_output;
    request_options.temperature_set = options.temperature_set;
    request_options.temperature = options.temperature;

    request_body = build_request(model, prompt, system_prompt,
                                 &request_options);
    response_text = api_request(endpoint, config.api_key, request_body,
                                &status);
    if (status < 200 || status >= 300)
        die_http_error(status, response_text);

    response = cJSON_Parse(response_text);
    output = validate_response(response);
    extract_response(output, &reasoning, &content);

    if (options.json) {
        print_json_summary(response, reasoning, content);
    } else {
        if (options.thinking)
            print_text(reasoning, stderr);
        print_text(content, stdout);
    }

    free(content);
    free(reasoning);
    cJSON_Delete(response);
    free(response_text);
    free(request_body);
    free(endpoint);
    free(prompt);
    free(system_prompt);
    free_config(&config);
    free_options(&options);
    return 0;
}
