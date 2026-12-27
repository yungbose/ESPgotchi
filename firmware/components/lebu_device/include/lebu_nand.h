#pragma once
#include "lebu.h"

/* Once, before the first tick or loader task. The volume stays mounted for Iris uploads. */
void lebu_nand_start(lebu_t *l);

/* Iris requests maintenance once. The game task switches to flash before the idle-priority sweep. */
bool nand_request_reclaim(void);
bool nand_reclaiming(void);
void nand_poll(lebu_t *l);
void device_use_flash(lebu_t *l);       /* excludes the picture loader during the switch */

/* Which of the file's pictures are kept in memory: see keep.h. rank 0 is needed most. From any task, after the start. */
void nand_rank(const char *group, int rank);
bool nand_ready(const char *group);     /* all of it is in memory; false without a file */
uint32_t nand_pages(void);              /* how many pages there are */
