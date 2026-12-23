#ifndef CBP_JSON_H
#define CBP_JSON_H

#include <stddef.h>

char *cbp_json_escape_alloc(const char *src, size_t len);
int cbp_json_looks_like_html(const char *body);
int cbp_json_has_api_error(const char *body);

#endif
