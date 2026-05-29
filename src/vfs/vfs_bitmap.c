#include "vfs_bitmap.h"
#include "vfs_core.h"
#include <stdio.h>

static int rw_byte(FILE *fp, int32_t addr, unsigned char *b, int write) {
    if (fseek(fp, addr, SEEK_SET) != 0) return -1;
    if (write) return (fwrite(b, 1, 1, fp) == 1) ? 0 : -1;
    return (fread(b, 1, 1, fp) == 1) ? 0 : -1;
}

int bitmap_get(Vfs *vfs, int32_t start_addr, int32_t index) {
    FILE *fp = vfs_fp(vfs);
    int32_t byte_off = index / 8;
    int bit = 7 - (index % 8);

    unsigned char b = 0;
    if (rw_byte(fp, start_addr + byte_off, &b, 0) != 0) return -1;
    return (b >> bit) & 1;
}

int bitmap_set(Vfs *vfs, int32_t start_addr, int32_t index, int value) {
    FILE *fp = vfs_fp(vfs);
    int32_t byte_off = index / 8;
    int bit = 7 - (index % 8);

    unsigned char b = 0;
    if (rw_byte(fp, start_addr + byte_off, &b, 0) != 0) return -1;

    if (value) b |=  (unsigned char)(1u << bit);
    else       b &= (unsigned char)~(1u << bit);

    if (rw_byte(fp, start_addr + byte_off, &b, 1) != 0) return -1;
    fflush(fp);
    return 0;
}

int bitmap_find_free(Vfs *vfs, int32_t start_addr, int32_t max_index, int32_t *out_index) {
    // 0 je reserved, začni od 1
    for (int32_t i = 1; i < max_index; i++) {
        int g = bitmap_get(vfs, start_addr, i);
        if (g == 0) { *out_index = i; return 0; }
        if (g < 0) return -1;
    }
    return -1;
}
