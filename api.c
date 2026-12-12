#include "api.h"

#include <ctype.h>
#include <cjson/cJSON.h>
#include <curl/curl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

typedef struct {
    char *data;
    size_t len;
} ResponseBuffer;

char *build_request(const char *model, const char *prompt,
                    const char *system_prompt, const RequestOptions *options)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *reasoning;
    char *body;

    if (!root)
        die("out of memory");
    cJSON_AddStringToObject(root, "model", model);
    cJSON_AddStringToObject(root, "input", prompt);
    cJSON_AddFalseToObject(root, "stream");
    if (system_prompt)
        cJSON_AddStringToObject(root, "instructions", system_prompt);
    reasoning = cJSON_AddObjectToObject(root, "reasoning");
    if (!reasoning) {
        cJSON_Delete(root);
        die("out of memory");
    }
    cJSON_AddStringToObject(reasoning, "effort",
                            options->thinking ? "high" : "none");
    if (options->temperature_set)
        cJSON_AddNumberToObject(root, "temperature", options->temperature);
    if (options->json_output) {
        cJSON *text = cJSON_AddObjectToObject(root, "text");
        cJSON *format = text ? cJSON_AddObjectToObject(text, "format") : NULL;

        if (!format) {
            cJSON_Delete(root);
            die("out of memory");
        }
        cJSON_AddStringToObject(format, "type", "json_object");
    }
    body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!body)
        die("out of memory");
    return body;
}

static size_t write_response(void *contents, size_t size, size_t nmemb,
                             void *userdata)
{
    ResponseBuffer *buffer = userdata;
    size_t total;
    char *data;

    if (size != 0 && nmemb > SIZE_MAX / size)
        return 0;
    total = size * nmemb;
    data = realloc(buffer->data, buffer->len + total + 1);
    if (!data)
        return 0;
    buffer->data = data;
    memcpy(buffer->data + buffer->len, contents, total);
    buffer->len += total;
    buffer->data[buffer->len] = '\0';
    return total;
}

char *api_request(const char *endpoint, const char *api_key,
                  const char *body, long *status)
{
    CURLcode result;
    CURL *curl;
    ResponseBuffer response = {0};
    struct curl_slist *headers = NULL;
    struct curl_slist *next;
    char *authorization;
    size_t auth_len;

    *status = 0;
    result = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (result != CURLE_OK)
        die("request failed: %s", curl_easy_strerror(result));
    curl = curl_easy_init();
    if (!curl) {
        curl_global_cleanup();
        die("request failed: cannot initialize curl");
    }

    auth_len = strlen("Authorization: Bearer ") + strlen(api_key) + 1;
    authorization = malloc(auth_len);
    if (!authorization) {
        curl_easy_cleanup(curl);
        curl_global_cleanup();
        die("out of memory");
    }
    snprintf(authorization, auth_len, "Authorization: Bearer %s", api_key);

    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (headers) {
        next = curl_slist_append(headers, authorization);
        if (!next) {
            curl_slist_free_all(headers);
            headers = NULL;
        } else {
            headers = next;
        }
    }
    free(authorization);
    if (!headers) {
        curl_easy_cleanup(curl);
        curl_global_cleanup();
        die("request failed: cannot initialize headers");
    }

    curl_easy_setopt(curl, CURLOPT_URL, endpoint);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)strlen(body));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_response);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "deepseek-cli");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);

    result = curl_easy_perform(curl);
    if (result != CURLE_OK) {
        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
        curl_global_cleanup();
        free(response.data);
        die("request failed: %s", curl_easy_strerror(result));
    }
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    curl_global_cleanup();

    if (!response.data)
        return xstrdup("");
    return response.data;
}

static char *api_error_message(const char *body)
{
    cJSON *root;
    cJSON *error;
    char *message = NULL;

    if (!body)
        return NULL;
    root = cJSON_Parse(body);
    if (!root)
        return NULL;
    error = cJSON_GetObjectItemCaseSensitive(root, "error");
    if (cJSON_IsObject(error)) {
        const char *value = json_string(error, "message");

        if (value)
            message = xstrdup(value);
    } else if (cJSON_IsString(error)) {
        message = xstrdup(error->valuestring);
    }
    cJSON_Delete(root);
    return message;
}

static void print_trimmed(FILE *out, const char *text)
{
    size_t len = strlen(text);

    while (len > 0 && isspace((unsigned char)text[len - 1]))
        len--;
    fwrite(text, 1, len, out);
}

void die_http_error(long status, const char *body)
{
    char *message = api_error_message(body);

    if (message) {
        fprintf(stderr, "deepseek: API error (HTTP %ld): %s\n", status,
                message);
        free(message);
    } else if (body && *body) {
        fprintf(stderr, "deepseek: API error (HTTP %ld): ", status);
        print_trimmed(stderr, body);
        fputc('\n', stderr);
    } else {
        fprintf(stderr, "deepseek: API error (HTTP %ld)\n", status);
    }
    exit(1);
}
