#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <curl/curl.h>

struct MemoryStruct {
    char *memory;
    size_t size;
};

static size_t WriteMemoryCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    struct MemoryStruct *mem = (struct MemoryStruct *)userp;

    char *ptr = realloc(mem->memory, mem->size + realsize + 1);
    if(!ptr) return 0;

    mem->memory = ptr;
    memcpy(&(mem->memory[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = 0;

    return realsize;
}

void query_gemini(const char* prompt, const char* api_key) {
    CURL *curl = curl_easy_init();
    if(!curl) return;

    struct MemoryStruct chunk = { malloc(1), 0 };

    const char *url = "https://generativelanguage.googleapis.com/v1beta/models/gemini-1.5-flash:generateContent";

    char json_payload[2048];
    snprintf(json_payload, sizeof(json_payload),
        "{\"contents\": [{\"parts\": [{\"text\": \"%s\"}]}]}", prompt);

    char key_header[512];
    snprintf(key_header, sizeof(key_header), "x-goog-api-key: %s", api_key);

    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, key_header);

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_payload);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Cbp-Client/1.0");

    printf("[*] Sending request to Gemini API via Cbp...\n");
    CURLcode res = curl_easy_perform(curl);

    if(res == CURLE_OK) {
        printf("\n--- Gemini Response ---\n%s\n-----------------------\n", chunk.memory);
    } else {
        fprintf(stderr, "[!] Request failed: %s\n", curl_easy_strerror(res));
    }

    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    free(chunk.memory);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s \"Your prompt here\"\n", argv[0]);
        return 1;
    }

    const char* api_key = getenv("GEMINI_API_KEY");
    if (!api_key || strlen(api_key) == 0) {
        printf("[!] Error: GEMINI_API_KEY environment variable is not set.\n");
        printf("    Run: export GEMINI_API_KEY='your_api_key'\n");
        return 1;
    }

    curl_global_init(CURL_GLOBAL_ALL);
    query_gemini(argv[1], api_key);
    curl_global_cleanup();

    return 0;
}
