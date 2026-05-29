#include "vfs_dir.h"
#include "vfs_core.h"
#include "vfs_inode.h"
#include "util.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>


static long data_block_offset(const Vfs *vfs, int32_t block_num) {
    return (long)vfs->sb.data_start_address + (long)block_num * (long)vfs->sb.cluster_size;
}

int dir_read_first_cluster(Vfs *vfs, const struct pseudo_inode *dir, struct directory_item *items, int max_items, int *out_count) {
    if (!dir || !dir->isDirectory) return -1;
    if (dir->direct1 <= 0) return -1;

    FILE *fp = vfs_fp(vfs);
    long off = data_block_offset(vfs, dir->direct1);
    if (fseek(fp, off, SEEK_SET) != 0) return -1;

    int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
    if (cap > max_items) cap = max_items;

    int readn = (int)fread(items, sizeof(struct directory_item), cap, fp);
    // count as "items with inode != 0"
    int cnt = 0;
    for (int i = 0; i < readn; i++) {
        if (items[i].inode != 0) cnt++;
    }
    if (out_count) *out_count = cnt;
    return readn;
}

int dir_find(Vfs *vfs, int32_t dir_inode_num, const char *name, int32_t *out_inode_num) {
    struct pseudo_inode dir;
    if (inode_read(vfs, dir_inode_num, &dir) != 0) return -1;
    if (!dir.isDirectory) return -1;

    char needle[12];
    name_to_83(needle, name);

    int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) return -1;

    FILE *fp = vfs_fp(vfs);
    if (fseek(fp, data_block_offset(vfs, dir.direct1), SEEK_SET) != 0) { free(buf); return -1; }
    fread(buf, sizeof(struct directory_item), (size_t)cap, fp);

    for (int i = 0; i < cap; i++) {
        if (buf[i].inode == 0) continue;
        if (strncmp(buf[i].item_name, needle, 12) == 0) {
            if (out_inode_num) *out_inode_num = buf[i].inode;
            free(buf);
            return 0;
        }
    }

    free(buf);
    return -1;
}

int dir_add(Vfs *vfs, int32_t dir_inode_num, const char *name, int32_t inode_num_to_add) {
    struct pseudo_inode dir;
    if (inode_read(vfs, dir_inode_num, &dir) != 0) return -1;
    if (!dir.isDirectory) return -1;

    // už existuje?
    int32_t tmp = 0;
    if (dir_find(vfs, dir_inode_num, name, &tmp) == 0) return -2;

    int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) return -1;

    FILE *fp = vfs_fp(vfs);
    long off = data_block_offset(vfs, dir.direct1);
    if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return -1; }
    fread(buf, sizeof(struct directory_item), (size_t)cap, fp);

    int slot = -1;
    for (int i = 0; i < cap; i++) {
        if (buf[i].inode == 0) { slot = i; break; }
    }
    if (slot < 0) { free(buf); return -1; } // cluster plný

    buf[slot].inode = inode_num_to_add;
    name_to_83(buf[slot].item_name, name);

    if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return -1; }
    fwrite(buf, sizeof(struct directory_item), (size_t)cap, fp);
    fflush(fp);

    dir.file_size += (int32_t)sizeof(struct directory_item);
    inode_write(vfs, dir_inode_num, &dir);

    free(buf);
    return 0;
}

int dir_remove(Vfs *vfs, int32_t dir_inode_num, const char *name) {
    if (!vfs || !name) return -1;

    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return -2;
    }

    struct pseudo_inode dir;
    if (inode_read(vfs, dir_inode_num, &dir) != 0) return -1;
    if (!dir.isDirectory) return -1;

    char needle[12];
    name_to_83(needle, name);

    int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) return -1;

    FILE *fp = vfs_fp(vfs);
    long off = data_block_offset(vfs, dir.direct1);
    if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return -1; }
    fread(buf, sizeof(struct directory_item), (size_t)cap, fp);

    int found = -1;
    for (int i = 0; i < cap; i++) {
        if (buf[i].inode == 0) continue;
        if (strncmp(buf[i].item_name, needle, 12) == 0) { found = i; break; }
    }
    if (found < 0) { free(buf); return -1; }

    if (buf[found].inode == vfs->cwd_inode) {
        free(buf);
        return -2;
    }

    buf[found].inode = 0;
    memset(buf[found].item_name, 0, 12);

    if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return -1; }
    fwrite(buf, sizeof(struct directory_item), (size_t)cap, fp);
    fflush(fp);

    free(buf);
    return 0;
}


bool dir_is_empty(Vfs *vfs, int32_t dir_inode_num) {
    struct pseudo_inode dir;
    if (inode_read(vfs, dir_inode_num, &dir) != 0) return false;
    if (!dir.isDirectory) return false;

    int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) return false;

    FILE *fp = vfs_fp(vfs);
    long off = data_block_offset(vfs, dir.direct1);
    if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return false; }
    fread(buf, sizeof(struct directory_item), (size_t)cap, fp);

    int real = 0;
    for (int i = 0; i < cap; i++) {
        if (buf[i].inode == 0) continue;
        if (strcmp(buf[i].item_name, ".") == 0) continue;
        if (strcmp(buf[i].item_name, "..") == 0) continue;
        real++;
    }

    free(buf);
    return (real == 0);
}
int dir_rename(Vfs *vfs, int32_t dir_inode_num, const char *oldname, const char *newname) {
    struct pseudo_inode dir;
    if (inode_read(vfs, dir_inode_num, &dir) != 0) return -1;
    if (!dir.isDirectory) return -1;

    // new exist?
    int32_t tmp = 0;
    if (dir_find(vfs, dir_inode_num, newname, &tmp) == 0) return -2;

    char old83[12], new83[12];
    name_to_83(old83, oldname);
    name_to_83(new83, newname);

    int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) return -1;

    FILE *fp = (FILE*)vfs->fp;
    long off = (long)vfs->sb.data_start_address + (long)dir.direct1 * (long)vfs->sb.cluster_size;
    if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return -1; }
    fread(buf, sizeof(struct directory_item), (size_t)cap, fp);

    int found = -1;
    for (int i = 0; i < cap; i++) {
        if (buf[i].inode == 0) continue;
        if (strncmp(buf[i].item_name, old83, 12) == 0) { found = i; break; }
    }
    if (found < 0) { free(buf); return -1; }

    memcpy(buf[found].item_name, new83, 12);

    if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return -1; }
    fwrite(buf, sizeof(struct directory_item), (size_t)cap, fp);
    fflush(fp);

    free(buf);
    return 0;
}

