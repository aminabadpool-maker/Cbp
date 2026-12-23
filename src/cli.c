#include "cli.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_stream_alloc(FILE *fp, size_t *out_len) {
    size_t cap = 4096;
    size_t len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;

    for (;;) {
        if (len + 1024 >= cap) {
            cap *= 2;
            char *tmp = realloc(buf, cap);
            if (!tmp) {
                free(buf);
                return NULL;
            }
            buf = tmp;
        }
        size_t n = fread(buf + len, 1, cap - len - 1, fp);
        len += n;
        if (n == 0) break;
    }
    buf[len] = '\0';
    if (out_len) *out_len = len;
    return buf;
}

int cbp_cli_parse(int argc, char **argv, cbp_cli_args *out) {
    if (!out) return -1;
    out->file_path = NULL;
    out->prompt_arg = NULL;
    out->show_help = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            out->show_help = 1;
            return 0;
        } else if (strcmp(argv[i], "-f") == 0) {
            if (i + 1 >= argc) return -1;
            out->file_path = argv[++i];
        } else if (argv[i][0] == '-') {
            return -1;
        } else if (!out->prompt_arg) {
            out->prompt_arg = argv[i];
        }
    }
    return 0;
}

char *cbp_read_file_alloc(const char *path, size_t *out_len) {
    if (!path) return NULL;
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    char *buf = read_stream_alloc(fp, out_len);
    fclose(fp);
    return buf;
}

char *cbp_read_stdin_alloc(size_t *out_len) {
    return read_stream_alloc(stdin, out_len);
}

void cbp_cli_print_usage(const char *prog) {
    fprintf(stderr,
            "Usage:\n"
            "  %s \"Your prompt here\"\n"
            "  %s -f path/to/prompt.txt\n"
            "  echo \"Your prompt\" | %s\n",
            prog, prog, prog);
}
