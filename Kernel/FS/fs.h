#ifndef KERNEL_FS_H
#define KERNEL_FS_H
#include <stdint.h>
typedef struct { uint32_t handle,size; uint8_t flags; } fs_node;
typedef int (*fs_visit)(void *,const char *,const fs_node *);
typedef struct fs {
    void *context;
    int (*lookup)(void *,const char *,fs_node *);
    int (*read)(void *,const fs_node *,uint32_t,void *,uint32_t,uint32_t *);
    int (*list)(void *,const fs_node *,fs_visit,void *);
    const char *name;
} fs;
struct cdfs; struct ramfs;
void fs_from_cdfs(fs *out,struct cdfs *backend);
void fs_from_ramfs(fs *out,struct ramfs *backend);
int fs_lookup(fs *filesystem,const char *path,fs_node *node);
int fs_read(fs *filesystem,const fs_node *node,uint32_t offset,void *buffer,uint32_t count,uint32_t *bytes_read);
int fs_list(fs *filesystem,const fs_node *directory,fs_visit visit,void *context);
#endif
