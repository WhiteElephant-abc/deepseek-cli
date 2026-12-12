#include "response.h"

#include <stdlib.h>
#include <string.h>

#include "util.h"

static void die_response_error(cJSON *error)
{
    const char *message = NULL;
    const char *code = NULL;

    if (cJSON_IsObject(error)) {
        message = json_string(error, "message");
        code = json_string(error, "code");
    } else if (cJSON_IsString(error)) {
        message = error->valuestring;
    }
    if (message)
        die("API error: %s", message);
    if (code)
        die("API error: %s", code);
    die("API error: response failed");
}

static void append_output_text(cJSON *output, const char *item_type,
                               const char *part_type, Buffer *buffer)
{
    cJSON *item = NULL;

    cJSON_ArrayForEach(item, output) {
        const char *type = json_string(item, "type");
        cJSON *content;
        cJSON *part = NULL;

        if (!type || strcmp(type, item_type) != 0)
            continue;
        content = cJSON_GetObjectItemCaseSensitive(item, "content");
        if (!cJSON_IsArray(content))
            continue;
        if (buffer->len > 0)
            buffer_append(buffer, "\n", 1);
        cJSON_ArrayForEach(part, content) {
            const char *part_kind = json_string(part, "type");
            const char *text = json_string(part, "text");

            if (part_kind && text && strcmp(part_kind, part_type) == 0)
                buffer_append(buffer, text, strlen(text));
        }
    }
}

cJSON *validate_response(cJSON *response)
{
    cJSON *error;
    cJSON *output;
    const char *status;

    if (!cJSON_IsObject(response))
        die("invalid API response");
    error = cJSON_GetObjectItemCaseSensitive(response, "error");
    if (error && !cJSON_IsNull(error))
        die_response_error(error);
    status = json_string(response, "status");
    if (status && strcmp(status, "failed") == 0)
        die("API error: response failed");
    output = cJSON_GetObjectItemCaseSensitive(response, "output");
    if (!cJSON_IsArray(output))
        die("invalid API response: missing output");
    return output;
}

void extract_response(cJSON *output, char **reasoning, char **content)
{
    Buffer reasoning_buffer = {0};
    Buffer content_buffer = {0};

    append_output_text(output, "reasoning", "reasoning_text",
                       &reasoning_buffer);
    append_output_text(output, "message", "output_text", &content_buffer);
    *reasoning = buffer_take(&reasoning_buffer);
    *content = buffer_take(&content_buffer);
}

void print_json_summary(cJSON *response, const char *reasoning,
                        const char *content)
{
    cJSON *result = cJSON_CreateObject();
    cJSON *message;
    cJSON *usage;
    cJSON *source_usage;
    const char *id;
    const char *model;
    char *text;

    if (!result)
        die("out of memory");
    id = json_string(response, "id");
    model = json_string(response, "model");
    cJSON_AddStringToObject(result, "id", id ? id : "");
    cJSON_AddNumberToObject(result, "created_at",
                            json_number(response, "created_at"));
    cJSON_AddStringToObject(result, "model", model ? model : "");
    message = cJSON_AddObjectToObject(result, "message");
    if (!message) {
        cJSON_Delete(result);
        die("out of memory");
    }
    cJSON_AddStringToObject(message, "reasoning", reasoning);
    cJSON_AddStringToObject(message, "content", content);
    usage = cJSON_AddObjectToObject(result, "usage");
    if (!usage) {
        cJSON_Delete(result);
        die("out of memory");
    }
    source_usage = cJSON_GetObjectItemCaseSensitive(response, "usage");
    if (cJSON_IsObject(source_usage)) {
        cJSON_AddNumberToObject(usage, "input_tokens",
                                json_number(source_usage, "input_tokens"));
        cJSON_AddNumberToObject(usage, "output_tokens",
                                json_number(source_usage, "output_tokens"));
    } else {
        cJSON_AddNumberToObject(usage, "input_tokens", 0);
        cJSON_AddNumberToObject(usage, "output_tokens", 0);
    }
    text = cJSON_PrintUnformatted(result);
    cJSON_Delete(result);
    if (!text)
        die("out of memory");
    puts(text);
    free(text);
}
