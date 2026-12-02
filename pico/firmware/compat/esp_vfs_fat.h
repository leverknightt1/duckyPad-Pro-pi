#pragma once
#include "sdmmc_cmd.h"
/* main.c sets the SD volume label; FatFs provides it (FF_USE_LABEL=1) */
#ifndef FF_DEFINED
int f_setlabel(const char *label);
#endif
