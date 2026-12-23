#include "config.h"
#include <stdlib.h>

int cbp_config_load(cbp_config *cfg) {
    if (!cfg) return -1;

    cfg->api_key = getenv("GEMINI_API_KEY");
    if (!cfg->api_key || cfg->api_key[0] == '\0') {
        return -1;
    }

    cfg->model = getenv("GEMINI_MODEL");
    if (!cfg->model || cfg->model[0] == '\0') {
        cfg->model = "gemini-2.5-flash";
    }

    cfg->connect_timeout_s = 10L;
    cfg->request_timeout_s = 60L;
    cfg->max_retries = 2;
    cfg->retry_base_delay_ms = 500L;
    return 0;
}
