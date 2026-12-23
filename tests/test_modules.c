#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "json.h"
#include "cli.h"

int main(void) {
    const char *raw = "a\"b\\c\nd\te";
    char *esc = cbp_json_escape_alloc(raw, strlen(raw));
    assert(esc != NULL);
    assert(strcmp(esc, "\"a\\\"b\\\\c\\nd\\te\"") == 0);
    free(esc);

    assert(cbp_json_looks_like_html("<!DOCTYPE html><html></html>") == 1);
    assert(cbp_json_looks_like_html("{\"candidates\":[]}") == 0);
    assert(cbp_json_has_api_error("{\"error\":{\"code\":403}}") == 1);
    assert(cbp_json_has_api_error("{\"ok\":true}") == 0);

    char *argv_ok[] = { "cbp", "-f", "prompt.txt" };
    cbp_cli_args args;
    assert(cbp_cli_parse(3, argv_ok, &args) == 0);
    assert(strcmp(args.file_path, "prompt.txt") == 0);

    char *argv_bad[] = { "cbp", "-z" };
    assert(cbp_cli_parse(2, argv_bad, &args) == -1);
    return 0;
}
