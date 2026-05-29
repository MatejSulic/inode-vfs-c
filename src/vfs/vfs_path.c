#include "vfs_path.h"
#include "vfs_inode.h"
#include "vfs_dir.h"
#include "util.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

static int is_abs(const char *p) { return p && p[0] == '/'; }

int path_resolve(Vfs *vfs, const char *path, int32_t *out_inode_num) {
    if (!vfs || !path || !*path) return -1;

    int32_t cur = is_abs(path) ? 1 : vfs->cwd_inode; // root inode = 1
    char tmp[VFS_PATH_MAX];
    strncpy(tmp, path, sizeof(tmp)-1);
    tmp[sizeof(tmp)-1] = 0;

    // strtok na "/" (přeskočí prázdný)
    char *save = NULL;
    char *tok = strtok_r(tmp, "/", &save);
    while (tok) {
        if (strcmp(tok, ".") == 0) {
            tok = strtok_r(NULL, "/", &save);
            continue;
        }
        if (strcmp(tok, "..") == 0) {
            int32_t parent = 0;
            if (dir_find(vfs, cur, "..", &parent) != 0) return -1;
            cur = parent;
            tok = strtok_r(NULL, "/", &save);
            continue;
        }

        int32_t next = 0;
        if (dir_find(vfs, cur, tok, &next) != 0) return -1;
        cur = next;
        tok = strtok_r(NULL, "/", &save);
    }

    if (out_inode_num) *out_inode_num = cur;
    return 0;
}

int path_resolve_parent(Vfs *vfs, const char *path, int32_t *out_parent_inode, char out_name[12]) {
    if (!path || !*path) return -1;

    // odřízni poslední komponentu
    char buf[VFS_PATH_MAX];
    strncpy(buf, path, sizeof(buf)-1);
    buf[sizeof(buf)-1] = 0;

    // trim trailing /
    size_t L = strlen(buf);
    while (L > 1 && buf[L-1] == '/') { buf[L-1] = 0; L--; }

    char *last = strrchr(buf, '/');
    const char *name = NULL;

    if (!last) {
        // relativní: "a"
        name = buf;
        if (out_parent_inode) *out_parent_inode = vfs->cwd_inode;
    } else if (last == buf) {
        // "/a"
        name = last + 1;
        if (out_parent_inode) *out_parent_inode = 1;
    } else {
        // "/x/y/a" nebo "x/y/a"
        name = last + 1;
        *last = 0;
        int32_t parent = 0;
        if (path_resolve(vfs, buf, &parent) != 0) return -1;
        if (out_parent_inode) *out_parent_inode = parent;
    }

    if (!name || !*name) return -1;
    name_to_83(out_name, name);
    return 0;
}

int path_build(Vfs *vfs, int32_t inode_num, char out_path[VFS_PATH_MAX]) {
    // složí cestu tak, že jde přes ".." až do rootu a hledá jméno v parent dir
    if (!out_path) return -1;
    if (inode_num == 1) { strncpy(out_path, "/", VFS_PATH_MAX-1); out_path[VFS_PATH_MAX-1]=0; return 0; }

    char parts[256][12];
    int part_count = 0;

    int32_t cur = inode_num;
    while (cur != 1 && part_count < 256) {
        int32_t parent = 0;
        if (dir_find(vfs, cur, "..", &parent) != 0) return -1;

        // najdi v parentu entry, která ukazuje na cur
        struct pseudo_inode pino;
        if (inode_read(vfs, parent, &pino) != 0) return -1;

        int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
        struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
        if (!buf) return -1;

        FILE *fp = (FILE*)vfs->fp;
        long off = (long)vfs->sb.data_start_address + (long)pino.direct1 * (long)vfs->sb.cluster_size;
        fseek(fp, off, SEEK_SET);
        fread(buf, sizeof(struct directory_item), (size_t)cap, fp);

        char found[12] = {0};
        for (int i = 0; i < cap; i++) {
            if (buf[i].inode == cur) {
                strncpy(found, buf[i].item_name, 11);
                found[11] = 0;
                break;
            }
        }
        free(buf);

        if (found[0] == 0) return -1;
        strncpy(parts[part_count++], found, 12);

        cur = parent;
    }

    // poskládej obráceně
    char res[VFS_PATH_MAX];
    res[0] = 0;
    strncat(res, "/", sizeof(res)-1);

    for (int i = part_count - 1; i >= 0; i--) {
        strncat(res, parts[i], sizeof(res)-strlen(res)-1);
        if (i != 0) strncat(res, "/", sizeof(res)-strlen(res)-1);
    }

    strncpy(out_path, res, VFS_PATH_MAX-1);
    out_path[VFS_PATH_MAX-1]=0;
    return 0;
}
