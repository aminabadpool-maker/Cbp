#ifndef CBP_CLI_H
#define CBP_CLI_H

#include <stddef.h>

typedef struct {
    const char *file_path;
    const char *prompt_arg;
    int show_help;
} cbp_cli_args;

int cbp_cli_parse(int argc, char **argv, cbp_cli_args *out);
char *cbp_read_file_alloc(const char *path, size_t *out_len);
char *cbp_read_stdin_alloc(size_t *out_len);
void cbp_cli_print_usage(const char *prog);

#endif
