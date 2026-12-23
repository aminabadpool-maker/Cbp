#ifndef CBP_JSON_H
#define CBP_JSON_H

#include <stddef.h>

char *cbp_json_escape_alloc(const char *src, size_t len);
int cbp_json_looks_like_html(const char *body);
int cbp_json_has_api_error(const char *body);

/* Recursive-descent JSON string/field extractors (return 1 on success, 0 on miss/error). */
int cbp_json_extract_string_alloc(const char *json, const char *key, char **out_val);
int cbp_json_extract_gemini_text_alloc(const char *json, char **out_text);

#endif
