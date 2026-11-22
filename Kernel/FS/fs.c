#include "fs.h"
#include "CDFS/cdfs.h"
#include "RamFS/ramfs.h"
typedef struct { fs_visit visit; void *context; } visit_bridge;
static int cdfs_visit_bridge(void *opaque,const char *name,const cdfs_node *node) {
    visit_bridge *b=opaque; fs_node n={node->lba,node->size,node->flags}; return b->visit(b->context,name,&n);
}
static int ramfs_visit_bridge(void *opaque,const char *name,const ramfs_node *node) {
    visit_bridge *b=opaque; fs_node n={node->offset,node->size,node->flags}; return b->visit(b->context,name,&n);
}
static int c_lookup(void *ctx,const char *path,fs_node *out) {
    cdfs_node n; int r=cdfs_lookup(ctx,path,&n); if(!r)*out=(fs_node){n.lba,n.size,n.flags}; return r;
}
static int c_read(void *ctx,const fs_node *n,uint32_t off,void *buf,uint32_t len,uint32_t *got) {
    cdfs_node node={n->handle,n->size,n->flags}; return cdfs_read(ctx,&node,off,buf,len,got);
}
static int c_list(void *ctx,const fs_node *n,fs_visit visit,void *opaque) {
    cdfs_node node={n->handle,n->size,n->flags}; visit_bridge b={visit,opaque}; return cdfs_list(ctx,&node,cdfs_visit_bridge,&b);
}
static int r_lookup(void *ctx,const char *path,fs_node *out) {
    ramfs_node n; int r=ramfs_lookup(ctx,path,&n); if(!r)*out=(fs_node){n.offset,n.size,n.flags}; return r;
}
static int r_read(void *ctx,const fs_node *n,uint32_t off,void *buf,uint32_t len,uint32_t *got) {
    ramfs_node node={n->handle,n->size,n->flags}; return ramfs_read(ctx,&node,off,buf,len,got);
}
static int r_list(void *ctx,const fs_node *n,fs_visit visit,void *opaque) {
    ramfs_node node={n->handle,n->size,n->flags}; visit_bridge b={visit,opaque}; return ramfs_list(ctx,&node,ramfs_visit_bridge,&b);
}
void fs_from_cdfs(fs *out,cdfs *backend) { *out=(fs){backend,c_lookup,c_read,c_list,"CDFS"}; }
void fs_from_ramfs(fs *out,ramfs *backend) { *out=(fs){backend,r_lookup,r_read,r_list,"RAMFS"}; }
int fs_lookup(fs *f,const char *p,fs_node *n) { return f&&f->lookup?f->lookup(f->context,p,n):-1; }
int fs_read(fs *f,const fs_node *n,uint32_t o,void *b,uint32_t c,uint32_t *g) { return f&&f->read?f->read(f->context,n,o,b,c,g):-1; }
int fs_list(fs *f,const fs_node *n,fs_visit v,void *c) { return f&&f->list?f->list(f->context,n,v,c):-1; }
