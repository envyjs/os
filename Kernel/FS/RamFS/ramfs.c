#include "ramfs.h"

#define CPIO_HEADER_SIZE 110u
#define RAMFS_DIRECTORY 2u
#define CPIO_TRAILER "TRAILER!!!"
typedef struct { uint32_t header,name,data,next,size,mode,name_size; } cpio_entry;

static uint32_t align4(uint32_t n) { return (n + 3u) & ~3u; }
static int hex8(const uint8_t *p, uint32_t *out) {
    uint32_t value=0;
    for(uint32_t i=0;i<8;i++) {
        uint8_t c=p[i]; uint32_t digit;
        if(c>='0'&&c<='9') digit=c-'0';
        else if(c>='a'&&c<='f') digit=c-'a'+10;
        else if(c>='A'&&c<='F') digit=c-'A'+10;
        else return 0;
        value=(value<<4)|digit;
    }
    *out=value; return 1;
}
static int entry_at(const ramfs *fs,uint32_t offset,cpio_entry *entry) {
    if(!fs||!fs->archive||!entry||offset>fs->size||fs->size-offset<CPIO_HEADER_SIZE) return 0;
    const uint8_t *p=fs->archive+offset;
    if(p[0]!='0'||p[1]!='7'||p[2]!='0'||p[3]!='7'||p[4]!='0'||p[5]!='1') return 0;
    uint32_t mode,size,namesize;
    if(!hex8(p+14,&mode)||!hex8(p+54,&size)||!hex8(p+94,&namesize)||!namesize) return 0;
    uint32_t name=offset+CPIO_HEADER_SIZE;
    if(name>fs->size||namesize>fs->size-name||fs->archive[name+namesize-1]) return 0;
    uint32_t data=align4(name+namesize);
    if(data>fs->size||size>fs->size-data) return 0;
    uint32_t next=align4(data+size);
    if(next>fs->size) return 0;
    *entry=(cpio_entry){offset,name,data,next,size,mode,namesize-1u};
    return 1;
}
static int name_equal(const uint8_t *a,uint32_t n,const char *b) {
    uint32_t i=0;
    for(;i<n&&b[i];i++) {
        char x=(char)a[i],y=b[i];
        if(x>='a'&&x<='z') x=(char)(x-'a'+'A');
        if(y>='a'&&y<='z') y=(char)(y-'a'+'A');
        if(x!=y) return 0;
    }
    return i==n&&!b[i];
}
static int find_path(ramfs *fs,const char *path,cpio_entry *out) {
    for(uint32_t off=0;off<fs->size;) {
        cpio_entry e; if(!entry_at(fs,off,&e)) return RAMFS_INVALID;
        const uint8_t *name=fs->archive+e.name;
        if(name_equal(name,e.name_size,CPIO_TRAILER)) return RAMFS_NOT_FOUND;
        if(name_equal(name,e.name_size,path)) { *out=e; return RAMFS_OK; }
        off=e.next;
    }
    return RAMFS_NOT_FOUND;
}
int ramfs_mount(ramfs *fs,const void *archive,uint32_t size) {
    if(!fs||!archive||size<CPIO_HEADER_SIZE) return RAMFS_INVALID;
    fs->archive=(const uint8_t *)archive; fs->size=size;
    fs->root=(ramfs_node){0,0,RAMFS_DIRECTORY};
    cpio_entry first;
    return entry_at(fs,0,&first)?RAMFS_OK:RAMFS_INVALID;
}
int ramfs_lookup(ramfs *fs,const char *path,ramfs_node *node) {
    if(!fs||!node||!path) return RAMFS_INVALID;
    while(*path=='/') path++;
    if(!*path) { *node=fs->root; return RAMFS_OK; }
    char full[1024]; uint32_t used=0;
    while(*path) {
        while(*path=='/') path++;
        if(!*path) break;
        const char *part=path; uint32_t n=0;
        while(*path&&*path!='/') { if(++n>255) return RAMFS_INVALID; path++; }
        if((n==1&&part[0]=='.')||(n==2&&part[0]=='.'&&part[1]=='.')) return RAMFS_UNSUPPORTED;
        if(used&&used+1+n>=sizeof(full)) return RAMFS_INVALID;
        if(!used&&n>=sizeof(full)) return RAMFS_INVALID;
        if(used) full[used++]='/';
        for(uint32_t i=0;i<n;i++) full[used++]=part[i];
    }
    full[used]=0;
    cpio_entry e; int result=find_path(fs,full,&e); if(result) return result;
    uint32_t kind=e.mode&0170000u;
    if(kind!=0040000u&&kind!=0100000u) return RAMFS_UNSUPPORTED;
    *node=(ramfs_node){kind==0040000u?e.header:e.data,e.size,(uint8_t)(kind==0040000u?RAMFS_DIRECTORY:0)};
    return RAMFS_OK;
}
int ramfs_read(ramfs *fs,const ramfs_node *node,uint32_t offset,void *buffer,uint32_t count,uint32_t *bytes_read) {
    if(bytes_read) *bytes_read=0;
    if(!fs||!node||(!buffer&&count)||!bytes_read) return RAMFS_INVALID;
    if(node->flags&RAMFS_DIRECTORY) return RAMFS_NOT_FILE;
    if(offset>=node->size||!count) return RAMFS_OK;
    uint32_t available=node->size-offset; if(count>available) count=available;
    if(node->offset>fs->size||offset>fs->size-node->offset||count>fs->size-node->offset-offset) return RAMFS_INVALID;
    const uint8_t *src=fs->archive+node->offset+offset; uint8_t *dst=(uint8_t *)buffer;
    for(uint32_t i=0;i<count;i++) dst[i]=src[i];
    *bytes_read=count; return RAMFS_OK;
}
int ramfs_list(ramfs *fs,const ramfs_node *dir,ramfs_visit visit,void *context) {
    if(!fs||!dir||!visit) return RAMFS_INVALID;
    if(!(dir->flags&RAMFS_DIRECTORY)) return RAMFS_NOT_FILE;
    char prefix[1024]; uint32_t prefix_len=0;
    if(dir->offset) {
        cpio_entry e; if(!entry_at(fs,dir->offset,&e)) return RAMFS_INVALID;
        const uint8_t *name=fs->archive+e.name;
        if(e.name_size>=sizeof(prefix)) return RAMFS_INVALID;
        for(;prefix_len<e.name_size;prefix_len++) prefix[prefix_len]=(char)name[prefix_len];
    }
    for(uint32_t off=0;off<fs->size;) {
        cpio_entry e; if(!entry_at(fs,off,&e)) return RAMFS_INVALID;
        const uint8_t *name=fs->archive+e.name; uint32_t start=0;
        if(name_equal(name,e.name_size,CPIO_TRAILER)) return RAMFS_OK;
        if(prefix_len) {
            if(e.name_size<=prefix_len||!name_equal(name,prefix_len,prefix)||name[prefix_len]!='/') { off=e.next; continue; }
            start=prefix_len+1;
        }
        uint32_t end=start; while(end<e.name_size&&name[end]!='/') end++;
        if(end>start&&end==e.name_size) {
            char leaf[256]; uint32_t len=end-start;
            if(len<sizeof(leaf)) {
                for(uint32_t i=0;i<len;i++) leaf[i]=(char)name[start+i]; leaf[len]=0;
                uint32_t kind=e.mode&0170000u;
                ramfs_node child={kind==0040000u?e.header:e.data,e.size,(uint8_t)(kind==0040000u?RAMFS_DIRECTORY:0)};
                if(!visit(context,leaf,&child)) return RAMFS_OK;
            }
        }
        off=e.next;
    }
    return RAMFS_OK;
}
