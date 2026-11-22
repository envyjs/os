#ifndef KERNEL_RAMFS_H
#define KERNEL_RAMFS_H
#include <stdint.h>

enum { RAMFS_OK = 0, RAMFS_IO = -1, RAMFS_INVALID = -2,
       RAMFS_NOT_FOUND = -3, RAMFS_UNSUPPORTED = -4, RAMFS_NOT_FILE = -5 };
typedef struct { uint32_t offset, size; uint8_t flags; } ramfs_node;
typedef struct ramfs { const uint8_t *archive; uint32_t size; ramfs_node root; } ramfs;
typedef int (*ramfs_visit)(void *context, const char *name, const ramfs_node *node);

/* Mount a read-only newc CPIO archive embedded in memory. */
int ramfs_mount(ramfs *fs, const void *archive, uint32_t size);
int ramfs_lookup(ramfs *fs, const char *path, ramfs_node *node);
int ramfs_read(ramfs *fs, const ramfs_node *node, uint32_t offset,
               void *buffer, uint32_t count, uint32_t *bytes_read);
int ramfs_list(ramfs *fs, const ramfs_node *directory, ramfs_visit visit, void *context);
#endif
