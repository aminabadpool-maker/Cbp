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

    /* Escaped controls, quotes, and UTF-16 surrogate pair (rocket U+1F680) */
    const char *gemini_json =
        "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"Line1\\nLine2 \\\"q\\\" \\\\u \\uD83D\\uDE80\"}]}}]}";
    char *extracted = NULL;
    assert(cbp_json_extract_gemini_text_alloc(gemini_json, &extracted) == 1);
    assert(extracted != NULL);
    assert(strcmp(extracted, "Line1\nLine2 \"q\" \\u \xF0\x9F\x9A\x80") == 0);
    free(extracted);

    /* Direct UTF-8 Persian text inside JSON */
    const char *fa_json = "{\"meta\":{\"note\":\"ok\"},\"text\":\"سلام دنیا — تست\"}";
    char *fa_out = NULL;
    assert(cbp_json_extract_string_alloc(fa_json, "text", &fa_out) == 1);
    assert(strcmp(fa_out, "سلام دنیا — تست") == 0);
    free(fa_out);

    /* Malformed JSON must fail cleanly */
    char *bad_out = NULL;
    assert(cbp_json_extract_string_alloc("{\"text\":\"unterminated}", "text", &bad_out) == 0);
    assert(bad_out == NULL);

    char *argv_ok[] = { "cbp", "-f", "prompt.txt" };
    cbp_cli_args args;
    assert(cbp_cli_parse(3, argv_ok, &args) == 0);
    assert(strcmp(args.file_path, "prompt.txt") == 0);

    char *argv_bad[] = { "cbp", "-z" };
    assert(cbp_cli_parse(2, argv_bad, &args) == -1);
    return 0;
}
