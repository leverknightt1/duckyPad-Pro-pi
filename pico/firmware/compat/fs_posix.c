/*
 * POSIX file API (fopen/fread/opendir/stat/...) on top of FatFs, so the
 * upstream code that uses "/sdcard/..." paths through ESP-IDF's VFS runs
 * unchanged. Implements the newlib syscalls plus the few POSIX calls newlib
 * leaves out on bare metal.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"
/* FatFs calls its directory type DIR, as does POSIX: rename FatFs's. */
#define DIR FF_DIR
#include "ff.h"
#undef DIR
#include "pico/stdio.h"
#include "dirent.h"

#define MOUNT_POINT "/sdcard"
#define FD_BASE 3
#define MAX_FILES 8

static FIL *files[MAX_FILES];
static SemaphoreHandle_t fs_mutex;

static void fs_lock(void)
{
    if (xTaskGetSchedulerState() != taskSCHEDULER_RUNNING)
        return;
    if (!fs_mutex)
        fs_mutex = xSemaphoreCreateRecursiveMutex();
    xSemaphoreTakeRecursive(fs_mutex, portMAX_DELAY);
}

static void fs_unlock(void)
{
    if (fs_mutex && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreGiveRecursive(fs_mutex);
}

/* "/sdcard/foo/bar.txt" -> "/foo/bar.txt"; "/sdcard" -> "/" */
static const char *to_ff_path(const char *path)
{
    size_t n = strlen(MOUNT_POINT);
    if (strncmp(path, MOUNT_POINT, n) == 0 && (path[n] == '/' || path[n] == 0))
        return path[n] ? path + n : "/";
    return path;
}

static int fr_to_errno(FRESULT fr)
{
    switch (fr) {
    case FR_OK: return 0;
    case FR_NO_FILE: case FR_NO_PATH: case FR_INVALID_NAME: return ENOENT;
    case FR_EXIST: return EEXIST;
    case FR_DENIED: case FR_WRITE_PROTECTED: return EACCES;
    case FR_TOO_MANY_OPEN_FILES: return EMFILE;
    case FR_NOT_ENOUGH_CORE: return ENOMEM;
    case FR_INVALID_OBJECT: return EBADF;
    default: return EIO;
    }
}

static FIL *fd_to_fil(int fd)
{
    int i = fd - FD_BASE;
    if (i < 0 || i >= MAX_FILES)
        return NULL;
    return files[i];
}

int _open(const char *name, int flags, ...)
{
    BYTE mode = 0;
    switch (flags & O_ACCMODE) {
    case O_RDONLY: mode = FA_READ; break;
    case O_WRONLY: mode = FA_WRITE; break;
    default: mode = FA_READ | FA_WRITE; break;
    }
    if ((flags & O_CREAT) && (flags & O_EXCL)) mode |= FA_CREATE_NEW;
    else if ((flags & O_CREAT) && (flags & O_TRUNC)) mode |= FA_CREATE_ALWAYS;
    else if (flags & O_CREAT) mode |= (flags & O_APPEND) ? FA_OPEN_APPEND : FA_OPEN_ALWAYS;
    else if (flags & O_APPEND) mode |= FA_OPEN_APPEND;

    fs_lock();
    int slot = -1;
    for (int i = 0; i < MAX_FILES; i++)
        if (!files[i]) { slot = i; break; }
    if (slot < 0) { fs_unlock(); errno = EMFILE; return -1; }
    FIL *f = malloc(sizeof(FIL));
    if (!f) { fs_unlock(); errno = ENOMEM; return -1; }
    FRESULT fr = f_open(f, to_ff_path(name), mode);
    if (fr == FR_OK && (flags & O_TRUNC) && !(flags & O_CREAT)) {
        f_truncate(f);
    }
    if (fr != FR_OK) {
        free(f);
        fs_unlock();
        errno = fr_to_errno(fr);
        return -1;
    }
    files[slot] = f;
    fs_unlock();
    return slot + FD_BASE;
}

int _close(int fd)
{
    FIL *f = fd_to_fil(fd);
    if (!f) { errno = EBADF; return -1; }
    fs_lock();
    FRESULT fr = f_close(f);
    free(f);
    files[fd - FD_BASE] = NULL;
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    return 0;
}

int _read(int fd, char *buf, int len)
{
    if (fd == 0)
        return 0;
    FIL *f = fd_to_fil(fd);
    if (!f) { errno = EBADF; return -1; }
    UINT br = 0;
    fs_lock();
    FRESULT fr = f_read(f, buf, (UINT)len, &br);
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    return (int)br;
}

int _write(int fd, const char *buf, int len)
{
    if (fd == 1 || fd == 2) {
        stdio_put_string(buf, len, false, true);
        return len;
    }
    FIL *f = fd_to_fil(fd);
    if (!f) { errno = EBADF; return -1; }
    UINT bw = 0;
    fs_lock();
    FRESULT fr = f_write(f, buf, (UINT)len, &bw);
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    return (int)bw;
}

off_t _lseek(int fd, off_t pos, int whence)
{
    FIL *f = fd_to_fil(fd);
    if (!f) { errno = EBADF; return -1; }
    FSIZE_t target;
    switch (whence) {
    case SEEK_SET: target = pos; break;
    case SEEK_CUR: target = f_tell(f) + pos; break;
    case SEEK_END: target = f_size(f) + pos; break;
    default: errno = EINVAL; return -1;
    }
    fs_lock();
    FRESULT fr = f_lseek(f, target);
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    return (off_t)f_tell(f);
}

int _fstat(int fd, struct stat *st)
{
    memset(st, 0, sizeof(*st));
    if (fd < FD_BASE) {
        st->st_mode = S_IFCHR;
        return 0;
    }
    FIL *f = fd_to_fil(fd);
    if (!f) { errno = EBADF; return -1; }
    st->st_mode = S_IFREG | 0666;
    st->st_size = f_size(f);
    st->st_blksize = 512;
    return 0;
}

int _isatty(int fd)
{
    return fd < FD_BASE;
}

int _stat(const char *path, struct stat *st)
{
    FILINFO fi;
    memset(st, 0, sizeof(*st));
    const char *p = to_ff_path(path);
    if (strcmp(p, "/") == 0) {
        st->st_mode = S_IFDIR | 0777;
        return 0;
    }
    fs_lock();
    FRESULT fr = f_stat(p, &fi);
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    st->st_mode = (fi.fattrib & AM_DIR) ? (S_IFDIR | 0777) : (S_IFREG | 0666);
    st->st_size = fi.fsize;
    return 0;
}

int stat(const char *path, struct stat *st)
{
    return _stat(path, st);
}

int _unlink(const char *path)
{
    fs_lock();
    FRESULT fr = f_unlink(to_ff_path(path));
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    return 0;
}

int unlink(const char *path)
{
    return _unlink(path);
}

int remove(const char *path)
{
    return _unlink(path);
}

int rename(const char *from, const char *to)
{
    fs_lock();
    FRESULT fr = f_rename(to_ff_path(from), to_ff_path(to));
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    return 0;
}

int mkdir(const char *path, mode_t mode)
{
    (void)mode;
    fs_lock();
    FRESULT fr = f_mkdir(to_ff_path(path));
    fs_unlock();
    if (fr != FR_OK) { errno = fr_to_errno(fr); return -1; }
    return 0;
}

int access(const char *path, int amode)
{
    (void)amode;
    struct stat st;
    return _stat(path, &st);
}

/* ---------------- directories ---------------- */
struct dp_dir {
    FF_DIR dir;
    struct dirent ent;
};

DIR *opendir(const char *path)
{
    DIR *d = malloc(sizeof(DIR));
    if (!d) { errno = ENOMEM; return NULL; }
    char p[FF_MAX_LFN + 1];
    strncpy(p, to_ff_path(path), sizeof(p) - 1);
    p[sizeof(p) - 1] = 0;
    size_t n = strlen(p);
    if (n > 1 && p[n - 1] == '/')
        p[n - 1] = 0;   /* FatFs rejects a trailing slash */
    fs_lock();
    FRESULT fr = f_opendir(&d->dir, p);
    fs_unlock();
    if (fr != FR_OK) {
        free(d);
        errno = fr_to_errno(fr);
        return NULL;
    }
    return d;
}

struct dirent *readdir(DIR *d)
{
    FILINFO fi;
    if (!d)
        return NULL;
    fs_lock();
    FRESULT fr = f_readdir(&d->dir, &fi);
    fs_unlock();
    if (fr != FR_OK || fi.fname[0] == 0)
        return NULL;
    strncpy(d->ent.d_name, fi.fname, sizeof(d->ent.d_name) - 1);
    d->ent.d_name[sizeof(d->ent.d_name) - 1] = 0;
    d->ent.d_type = (fi.fattrib & AM_DIR) ? DT_DIR : DT_REG;
    return &d->ent;
}

int closedir(DIR *d)
{
    if (!d)
        return -1;
    fs_lock();
    f_closedir(&d->dir);
    fs_unlock();
    free(d);
    return 0;
}
