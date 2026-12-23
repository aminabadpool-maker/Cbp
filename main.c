#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include <unistd.h>
#include <curl/curl.h>
#include "http_curl.h"
#include "json.h"

struct MemoryStruct {
    char *memory;
    size_t size;
};

static size_t WriteMemoryCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    struct MemoryStruct *mem = (struct MemoryStruct *)userp;

    char *ptr = realloc(mem->memory, mem->size + realsize + 1);
    if (!ptr) {
        fprintf(stderr, "[!] Error: Out of memory while receiving response.\n");
        return 0;
    }

    mem->memory = ptr;
    memcpy(&(mem->memory[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = '\0';

    return realsize;
}

static char *json_escape(const char *input) {
    if (!input) return NULL;

    size_t extra = 0;
    for (const unsigned char *p = (const unsigned char *)input; *p; p++) {
        switch (*p) {
            case '"':
            case '\\':
            case '\n':
            case '\r':
            case '\t':
                extra += 1;
                break;
            default:
                if (*p < 0x20) {
                    extra += 5;
                }
                break;
        }
    }

    size_t len = strlen(input);
    char *out = malloc(len + extra + 1);
    if (!out) return NULL;

    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)input[i];
        switch (c) {
            case '"':  out[j++] = '\\'; out[j++] = '"';  break;
            case '\\': out[j++] = '\\'; out[j++] = '\\'; break;
            case '\n': out[j++] = '\\'; out[j++] = 'n';  break;
            case '\r': out[j++] = '\\'; out[j++] = 'r';  break;
            case '\t': out[j++] = '\\'; out[j++] = 't';  break;
            default:
                if (c < 0x20) {
                    j += (size_t)snprintf(out + j, 7, "\\u%04x", c);
                } else {
                    out[j++] = (char)c;
                }
                break;
        }
    }
    out[j] = '\0';
    return out;
}

static char *build_json_payload(const char *escaped_prompt) {
    const char *prefix = "{\"contents\": [{\"parts\": [{\"text\": \"";
    const char *suffix = "\"}]}]}";

    size_t total_len = strlen(prefix) + strlen(escaped_prompt) + strlen(suffix) + 1;
    char *payload = malloc(total_len);
    if (!payload) return NULL;

    snprintf(payload, total_len, "%s%s%s", prefix, escaped_prompt, suffix);
    return payload;
}






static const char *resolve_model_name(void) {
    const char *env_model = getenv("GEMINI_MODEL");
    if (env_model && env_model[0] != '\0') {
        return env_model;
    }
    return "gemini-1.5-flash";
}

static char *read_stream_all(FILE *fp) {
    size_t cap = 1024;
    size_t len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    buf[0] = '\0';

    char tmp[1024];
    while (true) {
        size_t n = fread(tmp, 1, sizeof(tmp), fp);
        if (n > 0) {
            if (len + n + 1 > cap) {
                size_t new_cap = cap * 2;
                while (new_cap < len + n + 1) {
                    new_cap *= 2;
                }
                char *grown = realloc(buf, new_cap);
                if (!grown) {
                    free(buf);
                    return NULL;
                }
                buf = grown;
                cap = new_cap;
            }
            memcpy(buf + len, tmp, n);
            len += n;
            buf[len] = '\0';
        }
        if (n < sizeof(tmp)) {
            if (ferror(fp)) {
                free(buf);
                return NULL;
            }
            break;
        }
    }

    return buf;
}

static char *read_file_all(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "[!] Error: Cannot open prompt file '%s'.\n", path);
        return NULL;
    }
    char *content = read_stream_all(fp);
    fclose(fp);
    if (!content) {
        fprintf(stderr, "[!] Error: Failed while reading prompt file '%s'.\n", path);
        return NULL;
    }
    return content;
}

static void trim_trailing_newlines(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

int query_gemini(const char *prompt, const char *api_key, const char *model) {
    char *escaped_prompt = json_escape(prompt);
    if (!escaped_prompt) {
        fprintf(stderr, "[!] Error: Failed to allocate memory for escaped prompt.\n");
        return 1;
    }

    char *json_payload = build_json_payload(escaped_prompt);
    free(escaped_prompt);
    if (!json_payload) {
        fprintf(stderr, "[!] Error: Failed to allocate memory for JSON payload.\n");
        return 1;
    }

    struct MemoryStruct chunk;
    chunk.memory = malloc(1);
    chunk.size = 0;
    if (!chunk.memory) {
        fprintf(stderr, "[!] Error: Failed to allocate response buffer.\n");
        free(json_payload);
        return 1;
    }
    chunk.memory[0] = '\0';

    CURL *curl = curl_easy_init();
    if (!curl) {
        fprintf(stderr, "[!] Error: Failed to initialize libcurl.\n");
        free(chunk.memory);
        free(json_payload);
        return 1;
    }

    const char *url_prefix = "https://generativelanguage.googleapis.com/v1beta/models/";
    const char *url_suffix = ":generateContent";
    size_t url_len = strlen(url_prefix) + strlen(model) + strlen(url_suffix) + 1;
    char *url = malloc(url_len);
    if (!url) {
        fprintf(stderr, "[!] Error: Failed to allocate URL buffer.\n");
        curl_easy_cleanup(curl);
        free(chunk.memory);
        free(json_payload);
        return 1;
    }
    snprintf(url, url_len, "%s%s%s", url_prefix, model, url_suffix);

    size_t key_header_len = strlen("x-goog-api-key: ") + strlen(api_key) + 1;
    char *key_header = malloc(key_header_len);
    if (!key_header) {
        fprintf(stderr, "[!] Error: Failed to allocate header buffer.\n");
        free(url);
        curl_easy_cleanup(curl);
        free(chunk.memory);
        free(json_payload);
        return 1;
    }
    snprintf(key_header, key_header_len, "x-goog-api-key: %s", api_key);

    struct curl_slist *headers = NULL;
    struct curl_slist *tmp1 = curl_slist_append(headers, "Content-Type: application/json");
    if (tmp1) headers = tmp1;
    struct curl_slist *tmp2 = curl_slist_append(headers, key_header);
    if (tmp2) headers = tmp2;

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_payload);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Cbp-Client/1.4");
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);

    printf("[*] Sending request to Gemini API (%s) via Cbp...\n", model);
    cbp_http_result http_res = cbp_curl_post_with_retry(curl, 2, 500);
    CURLcode res = http_res.curl_code;

    if (res != CURLE_OK) {
        fprintf(stderr, "[!] Network error after %d attempt(s): %s\n",
                http_res.attempts, curl_easy_strerror(res));
    } else if (http_res.http_status < 200 || http_res.http_status >= 300) {
        const char *body = chunk.memory ? chunk.memory : "";
        int looks_like_html = cbp_json_looks_like_html(body);
        fprintf(stderr, "[!] HTTP %ld after %d attempt(s).\n",
                http_res.http_status, http_res.attempts);
        if (looks_like_html) {
            fprintf(stderr, "[!] Server returned HTML error page (suppressed).\n");
        } else if (body[0] != '\0') {
            fprintf(stderr, "[!] API error body: %.512s\n", body);
        }
        res = CURLE_HTTP_RETURNED_ERROR;
    }

    int exit_code = 0;
    if (res == CURLE_OK) {
        char *clean_text = NULL;
        if (!cbp_json_has_api_error(chunk.memory) && cbp_json_extract_gemini_text_alloc(chunk.memory, &clean_text)) {
            printf("\n%s\n", clean_text);
            free(clean_text);
        } else {
            fprintf(stderr, "\n--- Gemini Response ---\n%s\n-----------------------\n", chunk.memory);
            exit_code = 1;
        }
    } else {
        if (res != CURLE_HTTP_RETURNED_ERROR) {
            fprintf(stderr, "[!] Request failed: %s\n", curl_easy_strerror(res));
        }
        exit_code = 1;
    }

    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    free(key_header);
    free(url);
    free(chunk.memory);
    free(json_payload);
    return exit_code;
}

int main(int argc, char *argv[]) {
    char *prompt_buf = NULL;
    const char *prompt = NULL;

    if (argc >= 3 && strcmp(argv[1], "-f") == 0) {
        prompt_buf = read_file_all(argv[2]);
        if (!prompt_buf) return 1;
        trim_trailing_newlines(prompt_buf);
        prompt = prompt_buf;
    } else if (argc >= 2 && strcmp(argv[1], "-") != 0) {
        prompt = argv[1];
    } else {
        if (isatty(STDIN_FILENO)) {
            printf("Usage:\n");
            printf("  %s \"Your prompt here\"\n", argv[0]);
            printf("  %s -f path/to/prompt.txt\n", argv[0]);
            printf("  echo \"Your prompt\" | %s\n", argv[0]);
            return 1;
        }
        prompt_buf = read_stream_all(stdin);
        if (!prompt_buf) {
            fprintf(stderr, "[!] Error: Failed to read prompt from stdin.\n");
            return 1;
        }
        trim_trailing_newlines(prompt_buf);
        prompt = prompt_buf;
    }

    if (!prompt || prompt[0] == '\0') {
        fprintf(stderr, "[!] Error: Prompt is empty.\n");
        free(prompt_buf);
        return 1;
    }

    const char *api_key = getenv("GEMINI_API_KEY");
    if (!api_key || strlen(api_key) == 0) {
        printf("[!] Error: GEMINI_API_KEY environment variable is not set.\n");
        printf("    Run: export GEMINI_API_KEY='your_api_key'\n");
        free(prompt_buf);
        return 1;
    }

    const char *model = resolve_model_name();

    if (curl_global_init(CURL_GLOBAL_ALL) != CURLE_OK) {
        fprintf(stderr, "[!] Error: Failed to initialize global libcurl state.\n");
        free(prompt_buf);
        return 1;
    }

    int q_rc = query_gemini(prompt, api_key, model);
    curl_global_cleanup();
    free(prompt_buf);

    return q_rc;
}
