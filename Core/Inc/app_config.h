#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>

#define APP_CONFIG_CUBE_SPEED_DEFAULT      100
#define APP_CONFIG_PARTICLE_SPEED_DEFAULT  100
#define APP_CONFIG_SPEED_MIN               50
#define APP_CONFIG_SPEED_MAX               200
#define APP_CONFIG_SPEED_STEP              25

typedef struct {
    uint16_t cube_speed_percent;
    uint16_t particle_speed_percent;
} app_config_t;

void app_config_load(void);
int app_config_save(void);
const app_config_t *app_config_get(void);
app_config_t *app_config_mutable(void);
void app_config_set_defaults(void);
void app_config_clamp(app_config_t *cfg);

#endif
