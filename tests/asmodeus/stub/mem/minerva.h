#include <stdint.h>
typedef struct { uint32_t rate_khz, trained; } emc_table_t;
emc_table_t *minerva_get_mtc_table(void);
int minerva_get_mtc_table_entries(void);
