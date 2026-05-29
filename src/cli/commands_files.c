#include "commands.h"
#include "vfs_path.h"
#include "vfs_dir.h"
#include "vfs_inode.h"
#include "vfs_file.h"
#include "util.h"
#include "commands_files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_host_file(const char *path, unsigned char **out, int32_t *out_size) {
    *out = NULL; *out_size = 0;
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;

    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return -1; }
    long sz = ftell(fp);
    if (sz < 0) { fclose(fp); return -1; }
    if (fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return -1; }

    unsigned char *buf = (unsigned char*)malloc((size_t)sz + 1);
    if (!buf) { fclose(fp); return -1; }

    if (sz > 0 && fread(buf, 1, (size_t)sz, fp) != (size_t)sz) { free(buf); fclose(fp); return -1; }
    fclose(fp);

    buf[sz] = 0;
    *out = buf;
    *out_size = (int32_t)sz;
    return 0;
}

void cmd_incp(int argc, char **argv) {
    // incp s1 s2  (s1 host -> s2 vfs)
    if (argc != 3) { printf("PATH NOT FOUND\n"); return; }

    unsigned char *data = NULL;
    int32_t size = 0;
    if (read_host_file(argv[1], &data, &size) != 0) { printf("FILE NOT FOUND\n"); return; }

    int32_t parent = 0;
    char name83[12];
    if (path_resolve_parent(&g_vfs, argv[2], &parent, name83) != 0) { free(data); printf("PATH NOT FOUND\n"); return; }

    // exist?
    int32_t dummy = 0;
    if (dir_find(&g_vfs, parent, name83, &dummy) == 0) { free(data); printf("EXIST\n"); return; }

    int32_t new_inode = file_create_from_buffer(&g_vfs, parent, name83, data, size);
    free(data);

    if (new_inode < 0) {
        if (new_inode == -2) printf("FILE TOO BIG\n"); // > 5 direct bloků
        else printf("PATH NOT FOUND\n");
        return;
    }

    if (dir_add(&g_vfs, parent, name83, new_inode) != 0) {
        // rollback
        file_delete_inode(&g_vfs, new_inode);
        printf("PATH NOT FOUND\n");
        return;
    }

    printf("OK\n");
}

void cmd_cat(int argc, char **argv) {
    if (argc != 2) { printf("FILE NOT FOUND\n"); return; }

    int32_t inode0 = 0;
    if (path_resolve(&g_vfs, argv[1], &inode0) != 0) { printf("FILE NOT FOUND\n"); return; }

    // FOLLOW symlink chain
    int32_t inode = 0;
    if (vfs_follow_links(&g_vfs, inode0, &inode) != 0) { printf("FILE NOT FOUND\n"); return; }

    struct pseudo_inode ino;
    if (inode_read(&g_vfs, inode, &ino) != 0 || ino.isDirectory) { printf("FILE NOT FOUND\n"); return; }

    unsigned char *data = NULL;
    int32_t size = 0;
    if (file_read_all(&g_vfs, inode, &data, &size) != 0) { printf("FILE NOT FOUND\n"); return; }

    if (size > 0) fwrite(data, 1, (size_t)size, stdout);
    printf("\n");
    free(data);
}


void cmd_rm(int argc, char **argv) {
    if (argc != 2) { printf("FILE NOT FOUND\n"); return; }

    int32_t parent = 0;
    char name83[12];
    if (path_resolve_parent(&g_vfs, argv[1], &parent, name83) != 0) { printf("FILE NOT FOUND\n"); return; }

    int32_t inode = 0;
    if (dir_find(&g_vfs, parent, name83, &inode) != 0) { printf("FILE NOT FOUND\n"); return; }

    struct pseudo_inode ino;
    if (inode_read(&g_vfs, inode, &ino) != 0 || ino.isDirectory) { printf("FILE NOT FOUND\n"); return; }

    // odstraň entry z adresáře
    if (dir_remove(&g_vfs, parent, name83) != 0) { printf("FILE NOT FOUND\n"); return; }

    // uvolni inode + bloky
    if (file_delete_inode(&g_vfs, inode) != 0) { printf("FILE NOT FOUND\n"); return; }

    printf("OK\n");
}
