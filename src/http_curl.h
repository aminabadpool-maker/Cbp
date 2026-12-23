#ifndef CBP_HTTP_CURL_H
#define CBP_HTTP_CURL_H

#include <curl/curl.h>
#include <stddef.h>

typedef struct {
    CURLcode curl_code;
    long http_status;
    int attempts;
} cbp_http_result;

cbp_http_result cbp_curl_post_with_retry(
    CURL *curl,
    int max_retries,
    long base_delay_ms
);

#endif
