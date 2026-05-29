#include "vfs_inode.h"
#include "vfs_core.h"
#include <string.h>



int inode_read(Vfs *vfs, int32_t inode_num, struct pseudo_inode *out) {
    if (!out) return -1;
    FILE *fp = vfs_fp(vfs);
    long off = (long)vfs->sb.inode_start_address + (long)inode_num * (long)sizeof(struct pseudo_inode);
    if (fseek(fp, off, SEEK_SET) != 0) return -1;
    return (fread(out, sizeof(*out), 1, fp) == 1) ? 0 : -1;
}


int inode_write(Vfs *vfs, int32_t inode_num, const struct pseudo_inode *in) {
    if (!in) return -1;
    FILE *fp = vfs_fp(vfs);
    long off = (long)vfs->sb.inode_start_address + (long)inode_num * (long)sizeof(struct pseudo_inode);
    if (fseek(fp, off, SEEK_SET) != 0) return -1;
    if (fwrite(in, sizeof(*in), 1, fp) != 1) return -1;
    fflush(fp);
    return 0;
}
