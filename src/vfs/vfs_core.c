#include "vfs_core.h"
#include <string.h>

FILE *vfs_fp(Vfs *vfs) {
    return (FILE*)vfs->fp;
}

int vfs_open(Vfs *vfs, const char *filename) {
    memset(vfs, 0, sizeof(*vfs));

    strncpy(vfs->filename, filename, sizeof(vfs->filename) - 1);
    vfs->filename[sizeof(vfs->filename) - 1] = '\0';

    vfs->fp = fopen(filename, "r+b");
    if (!vfs->fp) {
        vfs->fp = fopen(filename, "w+b");
        if (!vfs->fp) return -1;
    }

    // zkus načíst superblock (pokud soubor prázdný, nebude formatted)
    (void)vfs_read_superblock(vfs);

    // start v rootu (inode 1) až po formatu, zatím default:
    vfs->cwd_inode = 1;
    strncpy(vfs->cwd_path, "/", sizeof(vfs->cwd_path)-1);
    return 0;
}


void vfs_close(Vfs *vfs) {
    if (vfs->fp) {
        fclose(vfs_fp(vfs));
        vfs->fp = NULL;
    }
}

bool vfs_is_formatted(const Vfs *vfs) {
    return (strncmp(vfs->sb.signature, VFS_SIGNATURE, 8) == 0);
}

int vfs_read_superblock(Vfs *vfs) {
    if (!vfs->fp) return -1;
    FILE *fp = vfs_fp(vfs);
    fseek(fp, 0, SEEK_SET);
    size_t r = fread(&vfs->sb, sizeof(vfs->sb), 1, fp);
    return (r == 1) ? 0 : -1;
}

int vfs_write_superblock(Vfs *vfs) {
    if (!vfs->fp) return -1;
    FILE *fp = vfs_fp(vfs);
    fseek(fp, 0, SEEK_SET);
    size_t w = fwrite(&vfs->sb, sizeof(vfs->sb), 1, fp);
    fflush(fp);
    return (w == 1) ? 0 : -1;
}
