#include "app_config.h"
#include "main.h"
#include <string.h>

#define APP_CONFIG_FLASH_ADDR    0x08060000u
#define APP_CONFIG_FLASH_SECTOR  FLASH_SECTOR_7
#define APP_CONFIG_MAGIC         0x43464F4Bu
#define APP_CONFIG_VERSION       1u

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint16_t cube_speed_percent;
    uint16_t particle_speed_percent;
    uint32_t crc32;
} app_config_record_t;

static app_config_t app_config;

static uint32_t app_config_crc32(const void *data, uint32_t len)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;

    for (uint32_t i = 0; i < len; i++) {
        crc ^= bytes[i];
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (crc & 1u) {
                crc = (crc >> 1) ^ 0xEDB88320u;
            } else {
                crc >>= 1;
            }
        }
    }

    return ~crc;
}

void app_config_set_defaults(void)
{
    app_config.cube_speed_percent = APP_CONFIG_CUBE_SPEED_DEFAULT;
    app_config.particle_speed_percent = APP_CONFIG_PARTICLE_SPEED_DEFAULT;
}

void app_config_clamp(app_config_t *cfg)
{
    if (cfg->cube_speed_percent < APP_CONFIG_SPEED_MIN) {
        cfg->cube_speed_percent = APP_CONFIG_SPEED_MIN;
    }
    if (cfg->cube_speed_percent > APP_CONFIG_SPEED_MAX) {
        cfg->cube_speed_percent = APP_CONFIG_SPEED_MAX;
    }
    if (cfg->particle_speed_percent < APP_CONFIG_SPEED_MIN) {
        cfg->particle_speed_percent = APP_CONFIG_SPEED_MIN;
    }
    if (cfg->particle_speed_percent > APP_CONFIG_SPEED_MAX) {
        cfg->particle_speed_percent = APP_CONFIG_SPEED_MAX;
    }
}

const app_config_t *app_config_get(void)
{
    return &app_config;
}

app_config_t *app_config_mutable(void)
{
    return &app_config;
}

void app_config_load(void)
{
    const app_config_record_t *record = (const app_config_record_t *)APP_CONFIG_FLASH_ADDR;
    uint32_t crc = app_config_crc32(record, sizeof(*record) - sizeof(record->crc32));

    if (record->magic == APP_CONFIG_MAGIC &&
        record->version == APP_CONFIG_VERSION &&
        record->size == sizeof(*record) &&
        record->crc32 == crc &&
        record->cube_speed_percent >= APP_CONFIG_SPEED_MIN &&
        record->cube_speed_percent <= APP_CONFIG_SPEED_MAX &&
        record->particle_speed_percent >= APP_CONFIG_SPEED_MIN &&
        record->particle_speed_percent <= APP_CONFIG_SPEED_MAX) {
        app_config.cube_speed_percent = record->cube_speed_percent;
        app_config.particle_speed_percent = record->particle_speed_percent;
        return;
    }

    app_config_set_defaults();
}

int app_config_save(void)
{
    app_config_record_t record = {
        .magic = APP_CONFIG_MAGIC,
        .version = APP_CONFIG_VERSION,
        .size = sizeof(app_config_record_t),
        .cube_speed_percent = app_config.cube_speed_percent,
        .particle_speed_percent = app_config.particle_speed_percent,
        .crc32 = 0,
    };
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t sector_error = 0;
    uint32_t addr = APP_CONFIG_FLASH_ADDR;
    const uint32_t *words = (const uint32_t *)&record;

    app_config_clamp(&app_config);
    record.cube_speed_percent = app_config.cube_speed_percent;
    record.particle_speed_percent = app_config.particle_speed_percent;
    record.crc32 = app_config_crc32(&record, sizeof(record) - sizeof(record.crc32));

    if (HAL_FLASH_Unlock() != HAL_OK) {
        return -1;
    }

    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.Sector = APP_CONFIG_FLASH_SECTOR;
    erase.NbSectors = 1;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3;

    if (HAL_FLASHEx_Erase(&erase, &sector_error) != HAL_OK) {
        HAL_FLASH_Lock();
        return -2;
    }

    for (uint32_t i = 0; i < sizeof(record) / sizeof(uint32_t); i++) {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, words[i]) != HAL_OK) {
            HAL_FLASH_Lock();
            return -3;
        }
        addr += sizeof(uint32_t);
    }

    HAL_FLASH_Lock();

    if (memcmp((const void *)APP_CONFIG_FLASH_ADDR, &record, sizeof(record)) != 0) {
        return -4;
    }

    return 0;
}
