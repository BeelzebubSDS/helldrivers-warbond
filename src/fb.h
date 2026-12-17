#pragma once
#include <stdint.h>
#include "hellforge_mod.h"

#define FB_ROWS 24u   /* the game's 21 rows and three new boosters */

typedef struct FbRow
{
    uint32_t item;        /* its catalogue item (owned through registered-items.json) */
    uint32_t stratagem;   /* the stratagem it grants each Helldiver */
    uint32_t text_upper, text_name, text_desc;
    uint64_t icon_a, icon_b; /* 0: Surplus EAT Allocation's icon */
} FbRow;

int fb_patch(HfMod* mod, const FbRow* rows, int count);   /* 1 done, 0 refused (nothing written), -1 partly written */
void fb_sync_rows(HfMod* mod);
uint8_t* fb_table(void);
