#include "Version.h"
#include <sdkconfig.h>
#include <esp_app_desc.h>

// Arduino çekirdeğinin zayıf varsayılan tanımını uygulama bilgileriyle değiştir.
const esp_app_desc_t esp_app_desc __attribute__((section(".rodata_desc"), used)) = {
    .magic_word = ESP_APP_DESC_MAGIC_WORD,
    .version = LAMP_VERSION,
    .project_name = "pardon_lamba",
    .time = __TIME__,
    .date = __DATE__,
    .idf_ver = CONFIG_IDF_INIT_VERSION,
    .min_efuse_blk_rev_full = CONFIG_ESP_EFUSE_BLOCK_REV_MIN_FULL,
    .max_efuse_blk_rev_full = CONFIG_ESP_EFUSE_BLOCK_REV_MAX_FULL,
    .mmu_page_size = __builtin_ctz(CONFIG_MMU_PAGE_SIZE)
};
