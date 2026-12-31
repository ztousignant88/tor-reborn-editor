#ifndef TOR_STEAM_BATTLE_CAPACITY_H
#define TOR_STEAM_BATTLE_CAPACITY_H

#include <stddef.h>
#include <stdint.h>

#define BATTLE_CAPACITY_MAX_UNITS 62

int battle_capacity_install(uint8_t *image, size_t image_size, int equipment_owns_history);
unsigned battle_capacity_unit_count(void);
uint32_t battle_capacity_history_key(const void *snapshot,uint32_t stock);
/* The units beyond the stock pool, as the history has them at one of its nodes (1 to 50). */
unsigned battle_capacity_export_units(unsigned node, void *out, unsigned room);
int battle_capacity_import_units(unsigned node, const void *in, unsigned bytes);
void *battle_capacity_copy_history(void *destination, const void *source, size_t size,
                                   void *(*native_copy)(void *, const void *, size_t));

#endif
