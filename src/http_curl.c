#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "http_curl.h"
#include <stdio.h>
#include <time.h>

static void sleep_ms(long ms) {
    if (ms <= 0) return;
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int is_retryable_status(long code) {
    return code == 429 || (code >= 500 && code <= 599);
}

cbp_http_result cbp_curl_post_with_retry(
    CURL *curl,
    int max_retries,
    long base_delay_ms
) {
    cbp_http_result out = {CURLE_OK, 0, 0};
    if (!curl) {
        out.curl_code = CURLE_BAD_FUNCTION_ARGUMENT;
        return out;
    }
    if (max_retries < 0) max_retries = 0;

    for (int attempt = 0; attempt <= max_retries; ++attempt) {
        out.attempts = attempt + 1;
        out.http_status = 0;
        out.curl_code = curl_easy_perform(curl);

        if (out.curl_code != CURLE_OK) {
            if (attempt < max_retries) {
                sleep_ms(base_delay_ms * (1L << attempt));
                continue;
            }
            break;
        }

        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &out.http_status);
        if (out.http_status >= 200 && out.http_status < 300) {
            break;
        }
        if (!is_retryable_status(out.http_status) || attempt == max_retries) {
            break;
        }
        sleep_ms(base_delay_ms * (1L << attempt));
    }
    return out;
}
