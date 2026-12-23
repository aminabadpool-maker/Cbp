#ifndef CBP_CONFIG_H
#define CBP_CONFIG_H

typedef struct {
    const char *api_key;
    const char *model;
    long connect_timeout_s;
    long request_timeout_s;
    int max_retries;
    long retry_base_delay_ms;
} cbp_config;

int cbp_config_load(cbp_config *cfg);

#endif
