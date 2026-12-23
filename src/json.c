#include "json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *cbp_json_escape_alloc(const char *src, size_t len) {
    if (!src) return NULL;

    size_t cap = len * 2 + 3;
    char *out = malloc(cap);
    if (!out) return NULL;

    size_t pos = 0;
    out[pos++] = '"';

    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)src[i];
        if (pos + 8 >= cap) {
            cap *= 2;
            char *tmp = realloc(out, cap);
            if (!tmp) {
                free(out);
                return NULL;
            }
            out = tmp;
        }
        switch (c) {
            case '"':  out[pos++] = '\\'; out[pos++] = '"'; break;
            case '\\': out[pos++] = '\\'; out[pos++] = '\\'; break;
            case '\n': out[pos++] = '\\'; out[pos++] = 'n'; break;
            case '\r': out[pos++] = '\\'; out[pos++] = 'r'; break;
            case '\t': out[pos++] = '\\'; out[pos++] = 't'; break;
            default:
                if (c < 0x20) {
                    int n = snprintf(out + pos, cap - pos, "\\u%04x", (unsigned)c);
                    if (n < 0) {
                        free(out);
                        return NULL;
                    }
                    pos += (size_t)n;
                } else {
                    out[pos++] = (char)c;
                }
                break;
        }
    }

    out[pos++] = '"';
    out[pos] = '\0';
    return out;
}

int cbp_json_looks_like_html(const char *body) {
    if (!body || body[0] == '\0') return 0;
    return (strncmp(body, "<!DOCTYPE", 9) == 0 ||
            strncmp(body, "<html", 5) == 0 ||
            body[0] == '<');
}

int cbp_json_has_api_error(const char *body) {
    if (!body) return 0;
    return strstr(body, "\"error\"") != NULL;
}
