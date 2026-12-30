#pragma once
#include <nvs.h>
#include <cstdint>
namespace StorageHealth {
enum Level {Unknown, Normal, Warning, Critical, Full};
extern nvs_stats_t stats;
extern esp_err_t status,lastWrite;
extern Level level;
void refresh(uint32_t,bool cleanup=false);
}
