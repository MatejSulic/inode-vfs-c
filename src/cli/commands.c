#include "commands.h"
#include "vfs_core.h"
#include "vfs_format.h"
#include "vfs_bitmap.h"
#include "vfs_inode.h"
#include "vfs_dir.h"
#include "vfs_path.h"
#include "util.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

Vfs g_vfs;

static int32_t inode_count_guess(const Vfs *vfs) {
    // stejné pravidlo jako ve formatu
    int32_t c = vfs->sb.cluster_count / 4;
    if (c < 16) c = 16;
    return c;
}

void cmd_format(int argc, char **argv) {
    (void)argc;
    int64_t sz = parse_size_to_bytes(argv[1]);
    if (sz < 0) { printf("CANNOT CREATE FILE\n"); return; }

    if (vfs_format(&g_vfs, sz) != 0) {
        printf("CANNOT CREATE FILE\n");
        return;
    }
    printf("OK\n");
}
void cmd_statfs(int argc, char **argv) {
    (void)argc; (void)argv;
    if (!vfs_is_formatted(&g_vfs)) { printf("CANNOT CREATE FILE\n"); return; }

    int32_t inode_count = inode_count_guess(&g_vfs);

    // inode 0 je rezervovaný (sentinel) -> nepočítat do statistik
    int32_t used_inodes = 0;
    for (int32_t i = 1; i < inode_count; i++) {
        int g = bitmap_get(&g_vfs, g_vfs.sb.bitmapi_start_address, i);
        if (g == 1) used_inodes++;
    }

    // block 0 je také rezervovaný -> nepočítat do statistik (volitelné, ale doporučené)
    int32_t used_blocks = 0;
    for (int32_t i = 1; i < g_vfs.sb.cluster_count; i++) {
        int g = bitmap_get(&g_vfs, g_vfs.sb.bitmap_start_address, i);
        if (g == 1) used_blocks++;
    }

    // Pro "free" počítej taky bez rezervovaných položek
    int32_t free_inodes = (inode_count - 1) - used_inodes;
    int32_t free_blocks = (g_vfs.sb.cluster_count - 1) - used_blocks;

    printf("Signature: %s\n", g_vfs.sb.signature);
    printf("Volume Descriptor: %s\n", g_vfs.sb.volume_descriptor);
    printf("Disk Size: %d B\n", g_vfs.sb.disk_size);
    printf("Cluster Size: %d B\n", g_vfs.sb.cluster_size);
    printf("Cluster Count: %d\n", g_vfs.sb.cluster_count);

    printf("Used blocks: %d\n", used_blocks);
    printf("Free blocks: %d\n", free_blocks);

    printf("Used inodes: %d\n", used_inodes);
    printf("Free inodes: %d\n", free_inodes);

    printf("OK\n");
}


void cmd_pwd(int argc, char **argv) {
    (void)argc; (void)argv;
    if (!vfs_is_formatted(&g_vfs)) { printf("PATH NOT FOUND\n"); return; }
    printf("%s\n", g_vfs.cwd_path);
}

void cmd_cd(int argc, char **argv) {
    (void)argc;
    if (!vfs_is_formatted(&g_vfs)) { printf("PATH NOT FOUND\n"); return; }

    int32_t target = 0;
    if (path_resolve(&g_vfs, argv[1], &target) != 0) { printf("PATH NOT FOUND\n"); return; }

    struct pseudo_inode ino;
    if (inode_read(&g_vfs, target, &ino) != 0 || !ino.isDirectory) { printf("PATH NOT FOUND\n"); return; }

    g_vfs.cwd_inode = target;
    path_build(&g_vfs, target, g_vfs.cwd_path);
    printf("OK\n");
}

static void ls_dir(int32_t dir_inode) {
    struct pseudo_inode dir;
    if (inode_read(&g_vfs, dir_inode, &dir) != 0 || !dir.isDirectory) { printf("PATH NOT FOUND\n"); return; }


    int cap = g_vfs.sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) { printf("PATH NOT FOUND\n"); return; }

    FILE *fp = (FILE*)g_vfs.fp;
    long off = (long)g_vfs.sb.data_start_address + (long)dir.direct1 * (long)g_vfs.sb.cluster_size;
    fseek(fp, off, SEEK_SET);
    fread(buf, sizeof(struct directory_item), (size_t)cap, fp);

    for (int i = 0; i < cap; i++) {

        if (buf[i].inode == 0) continue;
        if (strcmp(buf[i].item_name, ".") == 0) continue;
        if (strcmp(buf[i].item_name, "..") == 0) continue;

        struct pseudo_inode child;
        if (inode_read(&g_vfs, buf[i].inode, &child) != 0) continue;

        int islink = (!child.isDirectory && child.indirect2 == VFS_SYMLINK_MARKER);

        if (islink)                  printf("SLINK: %s\n", buf[i].item_name);
        else if (child.isDirectory)  printf("DIR: %s\n", buf[i].item_name);
        else                         printf("FILE: %s\n", buf[i].item_name);
    }


    free(buf);
}

void cmd_ls(int argc, char **argv) {
    if (!vfs_is_formatted(&g_vfs)) { printf("PATH NOT FOUND\n"); return; }

    if (argc == 1) {
        ls_dir(g_vfs.cwd_inode);
        return;
    }

    int32_t inode = 0;
    if (path_resolve(&g_vfs, argv[1], &inode) != 0) { printf("PATH NOT FOUND\n"); return; }

    struct pseudo_inode ino;
    if (inode_read(&g_vfs, inode, &ino) != 0) { printf("PATH NOT FOUND\n"); return; }

    if (!ino.isDirectory) {
        printf("FILE: %s\n", argv[1]);
        return;
    }
    ls_dir(inode);
}

void cmd_mkdir(int argc, char **argv) {
    (void)argc;
    if (!vfs_is_formatted(&g_vfs)) { printf("PATH NOT FOUND\n"); return; }

    int32_t parent = 0;
    char name83[12];
    if (path_resolve_parent(&g_vfs, argv[1], &parent, name83) != 0) { printf("PATH NOT FOUND\n"); return; }

    // exist?
    int32_t dummy = 0;
    if (dir_find(&g_vfs, parent, name83, &dummy) == 0) { printf("EXIST\n"); return; }

    // najdi free inode + free block
    int32_t inode_count = inode_count_guess(&g_vfs);

    int32_t new_ino = 0;
    if (bitmap_find_free(&g_vfs, g_vfs.sb.bitmapi_start_address, inode_count, &new_ino) != 0) { printf("PATH NOT FOUND\n"); return; }

    int32_t new_blk = 0;
    if (bitmap_find_free(&g_vfs, g_vfs.sb.bitmap_start_address, g_vfs.sb.cluster_count, &new_blk) != 0) { printf("PATH NOT FOUND\n"); return; }

    bitmap_set(&g_vfs, g_vfs.sb.bitmapi_start_address, new_ino, 1);
    bitmap_set(&g_vfs, g_vfs.sb.bitmap_start_address, new_blk, 1);

    // nový dir inode
    struct pseudo_inode d;
    memset(&d, 0, sizeof(d));
    d.nodeid = new_ino;
    d.isDirectory = true;
    d.references = 1;
    d.file_size = 2 * (int32_t)sizeof(struct directory_item);
    d.direct1 = new_blk;
    d.direct2 = VFS_PTR_NONE;
    d.direct3 = VFS_PTR_NONE;
    d.direct4 = VFS_PTR_NONE;
    d.direct5 = VFS_PTR_NONE;
    d.indirect1 = VFS_PTR_NONE;
    d.indirect2 = VFS_PTR_NONE;
    inode_write(&g_vfs, new_ino, &d);

    // napiš obsah diru (., ..) do bloku
    int cap = g_vfs.sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) { printf("PATH NOT FOUND\n"); return; }

    buf[0].inode = new_ino; name_to_83(buf[0].item_name, ".");
    buf[1].inode = parent;  name_to_83(buf[1].item_name, "..");

    FILE *fp = (FILE*)g_vfs.fp;
    long off = (long)g_vfs.sb.data_start_address + (long)new_blk * (long)g_vfs.sb.cluster_size;
    fseek(fp, off, SEEK_SET);
    fwrite(buf, sizeof(struct directory_item), (size_t)cap, fp);
    fflush(fp);
    free(buf);

    // přidej entry do parentu
    if (dir_add(&g_vfs, parent, name83, new_ino) != 0) { printf("PATH NOT FOUND\n"); return; }

    printf("OK\n");
}

void cmd_rmdir(int argc, char **argv) {
    (void)argc;
    if (!vfs_is_formatted(&g_vfs)) { printf("FILE NOT FOUND\n"); return; }

    int32_t parent = 0;
    char name83[12];
    if (path_resolve_parent(&g_vfs, argv[1], &parent, name83) != 0) {
        printf("FILE NOT FOUND\n");
        return;
    }

    int32_t target = 0;
    if (dir_find(&g_vfs, parent, name83, &target) != 0) {
        printf("FILE NOT FOUND\n");
        return;
    }

    struct pseudo_inode ino;
    if (inode_read(&g_vfs, target, &ino) != 0 || !ino.isDirectory) {
        printf("FILE NOT FOUND\n");
        return;
    }

    if (target == g_vfs.cwd_inode) {
        printf("CANNOT REMOVE CWD\n");
        return;
    }

    if (!dir_is_empty(&g_vfs, target)) { printf("NOT EMPTY\n"); return; }

    int rc = dir_remove(&g_vfs, parent, name83);
    if (rc == -2) { 
        printf("CANNOT REMOVE CWD\n");
        return;
    }
    if (rc != 0) {
        printf("FILE NOT FOUND\n");
        return;
    }

    // uvolni blok + inode
    bitmap_set(&g_vfs, g_vfs.sb.bitmap_start_address, ino.direct1, 0);
    bitmap_set(&g_vfs, g_vfs.sb.bitmapi_start_address, target, 0);

    // vynuluj inode
    struct pseudo_inode z;
    memset(&z, 0, sizeof(z));
    inode_write(&g_vfs, target, &z);

    printf("OK\n");
}


void cmd_stub_notimpl(int argc, char **argv) {
    (void)argc; (void)argv;
    printf("NOT IMPLEMENTED\n");
}
