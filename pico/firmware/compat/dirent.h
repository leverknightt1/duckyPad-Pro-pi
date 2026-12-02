/* Minimal POSIX directory API over FatFs (newlib has none on bare metal). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DT_UNKNOWN 0
#define DT_DIR     4
#define DT_REG     8

struct dirent {
    uint8_t d_type;
    char d_name[256];
};

typedef struct dp_dir DIR;

DIR *opendir(const char *path);
struct dirent *readdir(DIR *dir);
int closedir(DIR *dir);

#ifdef __cplusplus
}
#endif
