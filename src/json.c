#include "json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *p;
    const char *end;
    int error;
} json_parser;

typedef struct {
    char *data;
    size_t len;
    size_t cap;
    int oom;
} strbuf;

static int sb_reserve(strbuf *sb, size_t extra) {
    if (sb->oom) return 0;
    if (extra > (size_t)-1 - sb->len - 1) {
        sb->oom = 1;
        return 0;
    }
    size_t needed = sb->len + extra + 1;
    if (needed <= sb->cap) return 1;

    size_t new_cap = sb->cap ? sb->cap : 64;
    while (new_cap < needed) {
        if (new_cap > (size_t)-1 / 2) {
            new_cap = needed;
            break;
        }
        new_cap *= 2;
    }
    char *tmp = realloc(sb->data, new_cap);
    if (!tmp) {
        sb->oom = 1;
        return 0;
    }
    sb->data = tmp;
    sb->cap = new_cap;
    return 1;
}

static void sb_append_bytes(strbuf *sb, const char *src, size_t n) {
    if (!sb_reserve(sb, n)) return;
    memcpy(sb->data + sb->len, src, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
}

static void sb_append_char(strbuf *sb, char c) {
    sb_append_bytes(sb, &c, 1);
}

static void sb_append_utf8(strbuf *sb, unsigned int cp) {
    char utf8[4];
    size_t n = 0;
    if (cp <= 0x7Fu) {
        utf8[0] = (char)cp;
        n = 1;
    } else if (cp <= 0x7FFu) {
        utf8[0] = (char)(0xC0u | (cp >> 6));
        utf8[1] = (char)(0x80u | (cp & 0x3Fu));
        n = 2;
    } else if (cp <= 0xFFFFu) {
        utf8[0] = (char)(0xE0u | (cp >> 12));
        utf8[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        utf8[2] = (char)(0x80u | (cp & 0x3Fu));
        n = 3;
    } else if (cp <= 0x10FFFFu) {
        utf8[0] = (char)(0xF0u | (cp >> 18));
        utf8[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
        utf8[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        utf8[3] = (char)(0x80u | (cp & 0x3Fu));
        n = 4;
    } else {
        utf8[0] = (char)0xEFu;
        utf8[1] = (char)0xBFu;
        utf8[2] = (char)0xBDu;
        n = 3;
    }
    sb_append_bytes(sb, utf8, n);
}

static void skip_ws(json_parser *jp) {
    while (!jp->error && jp->p < jp->end) {
        char c = *jp->p;
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            jp->p++;
        } else {
            break;
        }
    }
}

static int parse_hex4(json_parser *jp, unsigned int *out) {
    if (jp->end - jp->p < 4) {
        jp->error = 1;
        return 0;
    }
    unsigned int val = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned char c = (unsigned char)jp->p[i];
        val <<= 4;
        if (c >= '0' && c <= '9') {
            val |= (unsigned int)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            val |= (unsigned int)(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            val |= (unsigned int)(c - 'A' + 10);
        } else {
            jp->error = 1;
            return 0;
        }
    }
    jp->p += 4;
    *out = val;
    return 1;
}

static int parse_string_raw(json_parser *jp, char **out_str) {
    skip_ws(jp);
    if (jp->error || jp->p >= jp->end || *jp->p != '"') {
        jp->error = 1;
        return 0;
    }
    jp->p++; /* consume '"' */

    strbuf sb = {NULL, 0, 0, 0};
    sb_reserve(&sb, 32);

    while (!jp->error && jp->p < jp->end) {
        unsigned char c = (unsigned char)*jp->p++;
        if (c == '"') {
            if (sb.oom) {
                free(sb.data);
                jp->error = 1;
                return 0;
            }
            if (!sb.data) {
                sb.data = malloc(1);
                if (!sb.data) {
                    jp->error = 1;
                    return 0;
                }
                sb.data[0] = '\0';
            }
            *out_str = sb.data;
            return 1;
        }
        if (c == '\\') {
            if (jp->p >= jp->end) {
                jp->error = 1;
                break;
            }
            char esc = *jp->p++;
            switch (esc) {
                case '"':  sb_append_char(&sb, '"'); break;
                case '\\': sb_append_char(&sb, '\\'); break;
                case '/':  sb_append_char(&sb, '/'); break;
                case 'b':  sb_append_char(&sb, '\b'); break;
                case 'f':  sb_append_char(&sb, '\f'); break;
                case 'n':  sb_append_char(&sb, '\n'); break;
                case 'r':  sb_append_char(&sb, '\r'); break;
                case 't':  sb_append_char(&sb, '\t'); break;
                case 'u': {
                    unsigned int u1 = 0;
                    if (!parse_hex4(jp, &u1)) break;
                    if (u1 >= 0xD800u && u1 <= 0xDBFFu) {
                        if (jp->end - jp->p >= 2 && jp->p[0] == '\\' && jp->p[1] == 'u') {
                            unsigned int u2 = 0;
                            jp->p += 2;
                            if (!parse_hex4(jp, &u2)) break;
                            if (u2 >= 0xDC00u && u2 <= 0xDFFFu) {
                                unsigned int cp = 0x10000u + (((u1 - 0xD800u) << 10) | (u2 - 0xDC00u));
                                sb_append_utf8(&sb, cp);
                            } else {
                                sb_append_utf8(&sb, 0xFFFDu);
                                sb_append_utf8(&sb, u2);
                            }
                        } else {
                            sb_append_utf8(&sb, 0xFFFDu);
                        }
                    } else {
                        sb_append_utf8(&sb, u1);
                    }
                    break;
                }
                default:
                    jp->error = 1;
                    break;
            }
        } else if (c < 0x20u) {
            jp->error = 1;
            break;
        } else {
            sb_append_char(&sb, (char)c);
        }
    }

    free(sb.data);
    jp->error = 1;
    return 0;
}

static int skip_value(json_parser *jp);

static int skip_array(json_parser *jp) {
    jp->p++; /* '[' */
    skip_ws(jp);
    if (jp->p < jp->end && *jp->p == ']') {
        jp->p++;
        return 1;
    }
    for (;;) {
        if (!skip_value(jp)) return 0;
        skip_ws(jp);
        if (jp->p >= jp->end) {
            jp->error = 1;
            return 0;
        }
        if (*jp->p == ']') {
            jp->p++;
            return 1;
        }
        if (*jp->p != ',') {
            jp->error = 1;
            return 0;
        }
        jp->p++;
    }
}

static int skip_object(json_parser *jp) {
    jp->p++; /* '{' */
    skip_ws(jp);
    if (jp->p < jp->end && *jp->p == '}') {
        jp->p++;
        return 1;
    }
    for (;;) {
        char *key = NULL;
        if (!parse_string_raw(jp, &key)) return 0;
        free(key);
        skip_ws(jp);
        if (jp->p >= jp->end || *jp->p != ':') {
            jp->error = 1;
            return 0;
        }
        jp->p++;
        if (!skip_value(jp)) return 0;
        skip_ws(jp);
        if (jp->p >= jp->end) {
            jp->error = 1;
            return 0;
        }
        if (*jp->p == '}') {
            jp->p++;
            return 1;
        }
        if (*jp->p != ',') {
            jp->error = 1;
            return 0;
        }
        jp->p++;
    }
}

static int skip_literal(json_parser *jp, const char *lit) {
    size_t n = strlen(lit);
    if ((size_t)(jp->end - jp->p) < n || strncmp(jp->p, lit, n) != 0) {
        jp->error = 1;
        return 0;
    }
    jp->p += n;
    return 1;
}

static int skip_number(json_parser *jp) {
    const char *start = jp->p;
    if (jp->p < jp->end && *jp->p == '-') jp->p++;
    if (jp->p >= jp->end) {
        jp->error = 1;
        return 0;
    }
    if (*jp->p == '0') {
        jp->p++;
    } else if (*jp->p >= '1' && *jp->p <= '9') {
        while (jp->p < jp->end && *jp->p >= '0' && *jp->p <= '9') jp->p++;
    } else {
        jp->error = 1;
        return 0;
    }
    if (jp->p < jp->end && *jp->p == '.') {
        jp->p++;
        if (jp->p >= jp->end || *jp->p < '0' || *jp->p > '9') {
            jp->error = 1;
            return 0;
        }
        while (jp->p < jp->end && *jp->p >= '0' && *jp->p <= '9') jp->p++;
    }
    if (jp->p < jp->end && (*jp->p == 'e' || *jp->p == 'E')) {
        jp->p++;
        if (jp->p < jp->end && (*jp->p == '+' || *jp->p == '-')) jp->p++;
        if (jp->p >= jp->end || *jp->p < '0' || *jp->p > '9') {
            jp->error = 1;
            return 0;
        }
        while (jp->p < jp->end && *jp->p >= '0' && *jp->p <= '9') jp->p++;
    }
    return jp->p > start;
}

static int skip_value(json_parser *jp) {
    skip_ws(jp);
    if (jp->error || jp->p >= jp->end) {
        jp->error = 1;
        return 0;
    }
    char c = *jp->p;
    if (c == '"') {
        char *s = NULL;
        int ok = parse_string_raw(jp, &s);
        free(s);
        return ok;
    }
    if (c == '{') return skip_object(jp);
    if (c == '[') return skip_array(jp);
    if (c == 't') return skip_literal(jp, "true");
    if (c == 'f') return skip_literal(jp, "false");
    if (c == 'n') return skip_literal(jp, "null");
    return skip_number(jp);
}

static int find_key_recursive(json_parser *jp, const char *target_key, char **out_val) {
    skip_ws(jp);
    if (jp->error || jp->p >= jp->end) return 0;

    if (*jp->p == '{') {
        jp->p++;
        skip_ws(jp);
        if (jp->p < jp->end && *jp->p == '}') {
            jp->p++;
            return 0;
        }
        for (;;) {
            char *k = NULL;
            if (!parse_string_raw(jp, &k)) return 0;
            skip_ws(jp);
            if (jp->p >= jp->end || *jp->p != ':') {
                free(k);
                jp->error = 1;
                return 0;
            }
            jp->p++;
            skip_ws(jp);

            int matched = (strcmp(k, target_key) == 0);
            free(k);

            if (matched && jp->p < jp->end && *jp->p == '"') {
                return parse_string_raw(jp, out_val);
            }
            if (find_key_recursive(jp, target_key, out_val)) {
                return 1;
            }
            if (jp->error) return 0;

            skip_ws(jp);
            if (jp->p >= jp->end) {
                jp->error = 1;
                return 0;
            }
            if (*jp->p == '}') {
                jp->p++;
                return 0;
            }
            if (*jp->p != ',') {
                jp->error = 1;
                return 0;
            }
            jp->p++;
        }
    } else if (*jp->p == '[') {
        jp->p++;
        skip_ws(jp);
        if (jp->p < jp->end && *jp->p == ']') {
            jp->p++;
            return 0;
        }
        for (;;) {
            if (find_key_recursive(jp, target_key, out_val)) {
                return 1;
            }
            if (jp->error) return 0;

            skip_ws(jp);
            if (jp->p >= jp->end) {
                jp->error = 1;
                return 0;
            }
            if (*jp->p == ']') {
                jp->p++;
                return 0;
            }
            if (*jp->p != ',') {
                jp->error = 1;
                return 0;
            }
            jp->p++;
        }
    }

    return skip_value(jp) && 0;
}

int cbp_json_extract_string_alloc(const char *json, const char *key, char **out_val) {
    if (!json || !key || !out_val) return 0;
    *out_val = NULL;

    json_parser jp = { json, json + strlen(json), 0 };
    char *val = NULL;
    if (!find_key_recursive(&jp, key, &val) || jp.error) {
        free(val);
        return 0;
    }
    *out_val = val;
    return 1;
}

int cbp_json_extract_gemini_text_alloc(const char *json, char **out_text) {
    return cbp_json_extract_string_alloc(json, "text", out_text);
}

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
