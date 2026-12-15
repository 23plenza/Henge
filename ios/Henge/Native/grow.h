#pragma once
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

// Little-endian hosts. Only called on an unpublished clone.
// Accept standard mirrored GPT with a single protective MBR entry.
static inline uint32_t hg_crc(const unsigned char *p, size_t n) {
    uint32_t c = ~0u;
    while (n--) {
        c ^= *p++;
        for (int j=0;j<8;j++) c = (c>>1) ^ ((c&1) ? 0xedb88320u : 0);
    }
    return ~c;
}
static inline uint64_t hg64(unsigned char *p) { uint64_t v; memcpy(&v,p,8); return v; }
static inline uint32_t hg32(unsigned char *p) { uint32_t v; memcpy(&v,p,4); return v; }
static inline void hg_put(unsigned char *p,uint64_t v) { memcpy(p,&v,8); }
static inline int hg_header(unsigned char *p) {
    if (memcmp(p,"EFI PART",8) || hg32(p+12)!=92) return 0;
    uint32_t old=hg32(p+16);
    memset(p+16,0,4);
    return old==hg_crc(p,92);
}
static inline void hg_seal(unsigned char *p) {
    uint32_t crc=hg_crc(p,92);
    memcpy(p+16,&crc,4);
}
static inline int henge_grow_clone(int fd) {
    struct stat st;
    const off_t target = (off_t)128<<30;
    if (fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size < (1LL<<30)
        || st.st_size>=target || st.st_size%4096) return 0;
    unsigned char m[512], a[4096], b[4096], entries[16384], mirror[16384];
    if (pread(fd,m,512,0)!=512 || m[510]!=85 || m[511]!=170 || m[450]!=238 ||
        m[466] || m[482] || m[498] || hg32(m+454)!=1) return 0;
    for (int s=512;s<=4096;s*=8) {
        uint64_t old=st.st_size/s-1, end=target/s-1, blocks=16384/s;
        if (pread(fd,a,s,s)!=s || !hg_header(a)) continue;
        if (pread(fd,b,s,st.st_size-s)!=s || !hg_header(b) ||
            hg64(a+24)!=1 || hg64(a+32)!=old || hg64(b+24)!=old || hg64(b+32)!=1 ||
            hg64(a+72)!=2 || hg64(b+72)!=old-blocks || memcmp(a+40,b+40,32) ||
            hg32(a+80)!=128 || hg32(a+84)!=128 || memcmp(a+80,b+80,12) ||
            hg64(a+40)<2+blocks || hg64(a+48)!=old-blocks-1 ||
            pread(fd,entries,16384,2*s)!=16384 ||
            pread(fd,mirror,16384,st.st_size-s-16384)!=16384 ||
            memcmp(entries,mirror,16384) || hg_crc(entries,16384)!=hg32(a+88)) return 0;
        for (int i=0;i<16384;i+=128) {
            if (!hg64(entries+i) && !hg64(entries+i+8)) continue;
            uint64_t first=hg64(entries+i+32), last=hg64(entries+i+40);
            if (first<hg64(a+40) || first>last || last>hg64(a+48)) return 0;
        }
        uint32_t sectors=(uint32_t)end;
        memcpy(m+458,&sectors,4);
        hg_put(a+32,end); hg_put(b+24,end); hg_put(b+72,end-blocks);
        hg_put(a+48,end-blocks-1); hg_put(b+48,end-blocks-1);
        hg_seal(a); hg_seal(b);
        memset(mirror,0,sizeof mirror);
        unsigned char zero[4096]={0};
        return !ftruncate(fd,target) &&
            pwrite(fd,entries,16384,target-s-16384)==16384 &&
            pwrite(fd,b,s,target-s)==s && pwrite(fd,a,s,s)==s &&
            pwrite(fd,m,512,0)==512 &&
            pwrite(fd,mirror,16384,st.st_size-s-16384)==16384 &&
            pwrite(fd,zero,s,st.st_size-s)==s && !fsync(fd);
    }
    return 0;
}

#ifdef __APPLE__
#include <sys/clonefile.h>
#include <fcntl.h>
#include <stdio.h>
// Atomic exchange leaves the original image at the backup path.
static inline int henge_expand_disk(const char *disk, const char *backup) {
    struct stat st;
    if (lstat(disk,&st) || !S_ISREG(st.st_mode) || clonefile(disk,backup,0)) return 0;
    int fd=open(backup,O_RDWR|O_NOFOLLOW);
    int ok=fd>=0 && henge_grow_clone(fd);
    if (fd>=0 && close(fd)) ok=0;
    if (ok && !renamex_np(disk,backup,RENAME_SWAP)) return 1;
    unlink(backup);
    return 0;
}
#endif
