#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "ff.h"
#include "pico/stdlib.h"
#include "game_storage.h"

#define FIRST_FILE 3
#define FILE_LIMIT 8

static FATFS filesystem;
static struct {
    FIL file;
    int flags;
    bool used;
} files[FILE_LIMIT];
static char root[24];

static bool playground_id(const char *name)
{
    return strlen(name) == 8 && strspn(name, "0123456789ABCDEF") == 8;
}

static int translate_error(FRESULT result)
{
    switch (result) {
    case FR_OK: return 0;
    case FR_NO_FILE: case FR_NO_PATH: errno = ENOENT; break;
    case FR_EXIST: errno = EEXIST; break;
    case FR_DENIED: errno = EACCES; break;
    case FR_WRITE_PROTECTED: errno = EROFS; break;
    case FR_INVALID_NAME: errno = EINVAL; break;
    default: errno = EIO; break;
    }
    return -1;
}

static int full_path(const char *path, char output[256])
{
    while (*path == '/')
        ++path;
    /* Only relative paths under the selected playground are supported. */
    if (!root[0] || strchr(path, ':') || strchr(path, '\\') || strstr(path, "..")) {
        errno = EINVAL;
        return -1;
    }
    if (snprintf(output, 256, "%s/%s", root, path) >= 256) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

static int file_slot(int fd)
{
    int slot = fd - FIRST_FILE;
    if (slot < 0 || slot >= FILE_LIMIT || !files[slot].used) {
        errno = EBADF;
        return -1;
    }
    return slot;
}

int game_storage_select(const char *name)
{
    if (!playground_id(name)) {
        errno = EINVAL;
        return -1;
    }
    if (translate_error(f_mount(&filesystem, "0:", 1)) < 0)
        return -1;
    FRESULT parent = f_mkdir("0:/NHPROBE");
    if (parent != FR_OK && parent != FR_EXIST)
        return translate_error(parent);
    snprintf(root, sizeof root, "0:/NHPROBE/%s", name);
    FRESULT result = f_mkdir(root);
    if (result != FR_OK && result != FR_EXIST)
        return translate_error(result);
    char path[32];
    snprintf(path, sizeof path, "%s/save", root);
    result = f_mkdir(path);
    return result == FR_EXIST ? 0 : translate_error(result);
}

int game_storage_prepare_play(const char **failed_file)
{
    static const char *const data[] = {"sysconf", "dungeon", "quest.dat"};
    static const char *const state[] = {"perm", "record", "logfile", "xlogfile"};
    char path[256];
    for (size_t i = 0; i < count_of(data); ++i) {
        FILINFO info;
        *failed_file = data[i];
        if (full_path(data[i], path) < 0 || translate_error(f_stat(path, &info)) < 0)
            return -1;
        if ((info.fattrib & AM_DIR) || !info.fsize) {
            errno = EINVAL;
            return -1;
        }
    }
    for (size_t i = 0; i < count_of(state); ++i) {
        FIL file;
        *failed_file = state[i];
        if (full_path(state[i], path) < 0 ||
            translate_error(f_open(&file, path, FA_OPEN_ALWAYS | FA_WRITE)) < 0 ||
            translate_error(f_close(&file)) < 0)
            return -1;
    }
    return 0;
}

/* NetHack writes the name uncompressed after the version and save-info
 * headers. Read only that bounded field; never restore from the picker. */
static void read_save_name(const char *path, char name[GAME_PLAYER_NAME_SIZE])
{
    FIL file;
    UINT got;
    int length;
    if (f_open(&file, path, FA_READ) != FR_OK)
        return;
    if (f_lseek(&file, game_save_name_offset()) == FR_OK &&
        f_read(&file, &length, sizeof length, &got) == FR_OK &&
        got == sizeof length && length == GAME_PLAYER_NAME_SIZE &&
        f_read(&file, name, GAME_PLAYER_NAME_SIZE, &got) == FR_OK &&
        got == GAME_PLAYER_NAME_SIZE) {
        name[GAME_PLAYER_NAME_SIZE - 1] = '\0';
        for (char *ch = name; *ch; ++ch)
            if ((unsigned char)*ch < 32 || (unsigned char)*ch >= 127)
                *ch = '?';
    } else {
        name[0] = '\0';
    }
    f_close(&file);
}

int game_storage_list(game_playground *entries, size_t capacity)
{
    absolute_time_t started = get_absolute_time();
    const char *operation = "mount";
    FRESULT result = f_mount(&filesystem, "0:", 1);
    if (result != FR_OK)
        goto read_error;
    DIR directory;
    operation = "open NHPROBE";
    result = f_opendir(&directory, "0:/NHPROBE");
    if (result == FR_NO_PATH || result == FR_NO_FILE)
        return 0;
    if (result != FR_OK)
        goto read_error;
    size_t count = 0;
    FILINFO entry, file;
    char path[42];
    while (count < capacity) {
        result = f_readdir(&directory, &entry);
        if (result != FR_OK || !entry.fname[0])
            break;
        if (!(entry.fattrib & AM_DIR) || !playground_id(entry.fname))
            continue;
        snprintf(path, sizeof path, "0:/NHPROBE/%.8s/dungeon", entry.fname);
        if (f_stat(path, &file) != FR_OK)
            continue;
        snprintf(path, sizeof path, "0:/NHPROBE/%.8s/quest.dat", entry.fname);
        if (f_stat(path, &file) != FR_OK)
            continue;
        game_playground *game = &entries[count++];
        strcpy(game->id, entry.fname);
        game->saves = 0;
        game->regular_name[0] = '\0';
        snprintf(path, sizeof path, "0:/NHPROBE/%s/save/" GAME_REGULAR_SAVE, game->id);
        if (f_stat(path, &file) == FR_OK && !(file.fattrib & AM_DIR)) {
            game->saves |= GAME_SAVE_NORMAL;
            read_save_name(path, game->regular_name);
        }
        snprintf(path, sizeof path, "0:/NHPROBE/%s/save/" GAME_WIZARD_SAVE, game->id);
        if (f_stat(path, &file) == FR_OK && !(file.fattrib & AM_DIR))
            game->saves |= GAME_SAVE_WIZARD;
    }
    f_closedir(&directory);
    if (result == FR_OK)
        return (int)count;
    operation = "read NHPROBE directory";

read_error:
    printf("SD: %s failed (FatFs %d, %lu ms)\r\n", operation, (int)result,
           (unsigned long)(absolute_time_diff_us(started, get_absolute_time()) / 1000));
    return translate_error(result);
}

int game_storage_erase_save(const char *id, unsigned profile)
{
    if (!playground_id(id) || (profile != GAME_SAVE_NORMAL && profile != GAME_SAVE_WIZARD)) {
        errno = EINVAL;
        return -1;
    }
    if (translate_error(f_mount(&filesystem, "0:", 1)) < 0)
        return -1;
    char path[42];
    snprintf(path, sizeof path, "0:/NHPROBE/%s/save/%s", id,
             profile == GAME_SAVE_NORMAL ? GAME_REGULAR_SAVE : GAME_WIZARD_SAVE);
    FILINFO info;
    if (translate_error(f_stat(path, &info)) < 0)
        return -1;
    if (info.fattrib & AM_DIR) {
        errno = EISDIR;
        return -1;
    }
    return translate_error(f_unlink(path));
}

/* Called from the confirmed-death path, after any life-saving or refusal
 * to die in wizard mode. SAVEF is relative to the selected playground. */
void pico_remove_dead_save(const char *name)
{
    if (!*name)
        return;
    if (unlink(name) == 0)
        puts("SAVE removed on death.");
    else if (errno != ENOENT)
        puts("ERR SD could not remove the dead character's save.");
}

void game_storage_sync(void)
{
    for (int i = 0; i < FILE_LIMIT; ++i) {
        if (files[i].used)
            f_sync(&files[i].file);
    }
}

int _open(const char *path, int flags, ...)
{
    char name[256];
    if (full_path(path, name) < 0)
        return -1;
    int slot = 0;
    while (slot < FILE_LIMIT && files[slot].used)
        ++slot;
    if (slot == FILE_LIMIT) {
        errno = EMFILE;
        return -1;
    }

    BYTE mode = 0;
    switch (flags & O_ACCMODE) {
    case O_RDONLY: mode = FA_READ; break;
    case O_WRONLY: mode = FA_WRITE; break;
    case O_RDWR: mode = FA_READ | FA_WRITE; break;
    default: errno = EINVAL; return -1;
    }
    if (flags & O_CREAT) {
        if (flags & O_EXCL)
            mode |= FA_CREATE_NEW;
        else if (flags & O_TRUNC)
            mode |= FA_CREATE_ALWAYS;
        else
            mode |= FA_OPEN_ALWAYS;
    }
    FIL *file = &files[slot].file;
    if (translate_error(f_open(file, name, mode)) < 0)
        return -1;
    if ((flags & O_TRUNC) && !(flags & O_CREAT) && translate_error(f_truncate(file)) < 0) {
        f_close(file);
        return -1;
    }
    files[slot].flags = flags;
    files[slot].used = true;
    return slot + FIRST_FILE;
}

int _close(int fd)
{
    int slot = file_slot(fd);
    if (slot < 0)
        return -1;
    if (translate_error(f_close(&files[slot].file)) < 0)
        return -1;
    files[slot].used = false;
    return 0;
}

_READ_WRITE_RETURN_TYPE _read(int fd, void *buffer, size_t length)
{
    game_sample_memory();
    if (fd == STDIN_FILENO) {
        return game_console_input(buffer, length);
    }
    int slot = file_slot(fd);
    UINT count;
    if (slot < 0 || translate_error(f_read(&files[slot].file, buffer, length, &count)) < 0)
        return -1;
    return count;
}

_READ_WRITE_RETURN_TYPE _write(int fd, const void *buffer, size_t length)
{
    if (fd == STDOUT_FILENO || fd == STDERR_FILENO) {
        game_console_display(buffer, length);
        stdio_put_string(buffer, length, false, true);
        return length;
    }
    game_sample_memory();
    int slot = file_slot(fd);
    if (slot < 0)
        return -1;
    FIL *file = &files[slot].file;
    if ((files[slot].flags & O_APPEND) && translate_error(f_lseek(file, f_size(file))) < 0)
        return -1;
    UINT count;
    if (translate_error(f_write(file, buffer, length, &count)) < 0)
        return -1;
    return count;
}

off_t _lseek(int fd, off_t offset, int whence)
{
    int slot = file_slot(fd);
    if (slot < 0)
        return -1;
    FIL *file = &files[slot].file;
    int64_t position = offset;
    switch (whence) {
    case SEEK_CUR: position += f_tell(file); break;
    case SEEK_END: position += f_size(file); break;
    case SEEK_SET: break;
    default: errno = EINVAL; return -1;
    }
    if (position < 0 || position > INT32_MAX) {
        errno = EINVAL;
        return -1;
    }
    if (translate_error(f_lseek(file, position)) < 0)
        return -1;
    return f_tell(file);
}

int _stat(const char *path, struct stat *status)
{
    char name[256];
    FILINFO info;
    if (full_path(path, name) < 0 || translate_error(f_stat(name, &info)) < 0)
        return -1;
    *status = (struct stat){0};
    status->st_mode = (info.fattrib & AM_DIR ? S_IFDIR : S_IFREG) | 0660;
    status->st_size = info.fsize;
    return 0;
}

int _fstat(int fd, struct stat *status)
{
    *status = (struct stat){0};
    if (fd >= 0 && fd <= STDERR_FILENO) {
        status->st_mode = S_IFCHR;
        return 0;
    }
    int slot = file_slot(fd);
    if (slot < 0)
        return -1;
    status->st_mode = S_IFREG | 0660;
    status->st_size = f_size(&files[slot].file);
    return 0;
}

int _unlink(const char *path)
{
    char name[256];
    return full_path(path, name) < 0 ? -1 : translate_error(f_unlink(name));
}

int rename(const char *from, const char *to)
{
    char old[256], new[256];
    if (full_path(from, old) < 0 || full_path(to, new) < 0)
        return -1;
    /* The prototype never deletes an existing destination to force a rename. */
    return translate_error(f_rename(old, new));
}

int access(const char *path, int mode)
{
    (void)mode;
    struct stat status;
    return _stat(path, &status);
}

int creat(const char *path, mode_t mode)
{
    return _open(path, O_CREAT | O_WRONLY | O_TRUNC, mode);
}

/* One process, one player, the game always starts in the playground root. */
int chdir(const char *path)
{
    if (!strcmp(path, "/") || !strcmp(path, "."))
        return 0;
    errno = ENOTSUP;
    return -1;
}

char *getcwd(char *path, size_t size)
{
    if (size < 2) {
        errno = ERANGE;
        return NULL;
    }
    return strcpy(path, "/");
}

int chmod(const char *path, mode_t mode) { (void)mode; return access(path, F_OK); }
mode_t umask(mode_t mode) { (void)mode; return 0; }
uid_t getuid(void) { return 1; }
char *getlogin(void) { return "player"; }
static struct passwd identity = {.pw_name = "player", .pw_uid = 1, .pw_dir = "/"};
struct passwd *getpwuid(uid_t uid) { return uid == 1 ? &identity : NULL; }
struct passwd *getpwnam(const char *name) { return !strcmp(name, "player") ? &identity : NULL; }
unsigned sleep(unsigned seconds) { sleep_ms((uint64_t)seconds * 1000); return 0; }
