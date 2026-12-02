#pragma once
#include <stdint.h>
int32_t sceSystemServiceLoadExec(const char *path, const char *args[]);
int32_t sceSystemServiceHideSplashScreen(void);
