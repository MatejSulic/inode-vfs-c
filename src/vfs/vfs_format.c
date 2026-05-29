#include "vfs_format.h"
#include "vfs_core.h"
#include "vfs_bitmap.h"
#include "vfs_inode.h"
#include "vfs_dir.h"
#include "util.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>


/**
 * Zaokrouhlí a dolů na násobek b.
 * 
 * Args:
 *   a: hodnota.
 *   b: krok.
 * Returns:
 *   floor(a/b)*b.
 * Proč:
 *   Počet clusterů počítáme z velikosti disku zaokrouhlené na velikost clusteru.
 */
static int64_t round_down(int64_t a, int64_t b) { return (a / b) * b; }

int vfs_format(Vfs *vfs, int64_t disk_size_bytes) {
     if (!vfs) return -1;
    if (disk_size_bytes < VFS_MIN_DISK_SIZE) return -1;

    if (vfs->fp) {
        fflush(vfs->fp);
        fclose(vfs->fp);
        vfs->fp = NULL;
    }

    vfs->fp = fopen(vfs->filename, "w+b");  
    if (!vfs->fp) return -1;

    FILE *fp = vfs->fp;

    // nastav velikost souboru na disk_size_bytes (zvetsi i zmensi)
    if (fseek(fp, disk_size_bytes - 1, SEEK_SET) != 0) return -1;
    if (fwrite("\0", 1, 1, fp) != 1) return -1;
    fflush(fp);

    int32_t cluster_size = VFS_CLUSTER_SIZE;
    int32_t cluster_count = (int32_t)(round_down(disk_size_bytes, cluster_size) / cluster_size);

    // 1 inode na 4 clustery (+ něco)
    int32_t inode_count = cluster_count / 4;
    if (inode_count < 16) inode_count = 16;

    int32_t bitmapi_size = (inode_count / 8) + 1;
    int32_t bitmapd_size = (cluster_count / 8) + 1;

    int32_t sb_size = (int32_t)sizeof(struct superblock);
    int32_t bitmapi_start = sb_size;
    int32_t bitmapd_start = bitmapi_start + bitmapi_size;
    int32_t inode_start   = bitmapd_start + bitmapd_size;

    int32_t inode_table_size = inode_count * (int32_t)sizeof(struct pseudo_inode);
    int32_t data_start  = inode_start + inode_table_size;

    memset(&vfs->sb, 0, sizeof(vfs->sb));
    snprintf(vfs->sb.signature, sizeof(vfs->sb.signature), "%s", VFS_SIGNATURE);
    snprintf(vfs->sb.volume_descriptor, sizeof(vfs->sb.volume_descriptor), "%s", VFS_DESC);
    vfs->sb.disk_size = (int32_t)disk_size_bytes;
    vfs->sb.cluster_size = cluster_size;
    vfs->sb.cluster_count = cluster_count;
    vfs->sb.bitmapi_start_address = bitmapi_start;
    vfs->sb.bitmap_start_address  = bitmapd_start;
    vfs->sb.inode_start_address   = inode_start;
    vfs->sb.data_start_address    = data_start;

    if (vfs_write_superblock(vfs) != 0) return -1;

    // vynuluj bitmapy
    unsigned char *z1 = (unsigned char*)calloc((size_t)bitmapi_size, 1);
    unsigned char *z2 = (unsigned char*)calloc((size_t)bitmapd_size, 1);
    if (!z1 || !z2) { free(z1); free(z2); return -1; }

    fseek(fp, bitmapi_start, SEEK_SET); fwrite(z1, 1, (size_t)bitmapi_size, fp);
    fseek(fp, bitmapd_start, SEEK_SET); fwrite(z2, 1, (size_t)bitmapd_size, fp);
    fflush(fp);
    free(z1); free(z2);

    // vynuluj inode tabulku
    struct pseudo_inode empty;
    memset(&empty, 0, sizeof(empty));
    for (int32_t i = 0; i < inode_count; i++) {
        inode_write(vfs, i, &empty);
    }

    // rezervuj inode 0 a block 0 jako "occupied", root bude inode 1, root data block 1
    bitmap_set(vfs, bitmapi_start, 0, 1);
    bitmap_set(vfs, bitmapd_start, 0, 1);

    bitmap_set(vfs, bitmapi_start, 1, 1);
    bitmap_set(vfs, bitmapd_start, 1, 1);

    // root inode = 1
    struct pseudo_inode root;
    memset(&root, 0, sizeof(root));
    root.nodeid = 1;
    root.isDirectory = true;
    root.references = 1;
    root.file_size = 2 * (int32_t)sizeof(struct directory_item);
    root.direct1 = 1;
    root.direct2 = VFS_PTR_NONE;
    root.direct3 = VFS_PTR_NONE;
    root.direct4 = VFS_PTR_NONE;
    root.direct5 = VFS_PTR_NONE;
    root.indirect1 = VFS_PTR_NONE;
    root.indirect2 = VFS_PTR_NONE;
    inode_write(vfs, 1, &root);

    // root dir content: "." ".."
    int cap = vfs->sb.cluster_size / (int)sizeof(struct directory_item);
    struct directory_item *buf = (struct directory_item*)calloc((size_t)cap, sizeof(struct directory_item));
    if (!buf) return -1;

    buf[0].inode = 1; name_to_83(buf[0].item_name, ".");
    buf[1].inode = 1; name_to_83(buf[1].item_name, "..");

    long off = (long)vfs->sb.data_start_address + (long)1 * (long)vfs->sb.cluster_size;
    fseek(fp, off, SEEK_SET);
    fwrite(buf, sizeof(struct directory_item), (size_t)cap, fp);
    fflush(fp);
    free(buf);

    vfs->cwd_inode = 1;
    strncpy(vfs->cwd_path, "/", sizeof(vfs->cwd_path)-1);
    return 0;
}
