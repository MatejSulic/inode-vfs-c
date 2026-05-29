#include "vfs_file.h"
#include "vfs_core.h"
#include "vfs_bitmap.h"
#include "vfs_inode.h"
#include "util.h"
#include "vfs_path.h"   // kvůli symlink follow

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>

static int32_t inode_count_guess(const Vfs *vfs) {
    int32_t c = vfs->sb.cluster_count / 4;
    if (c < 16) c = 16;
    return c;
}

static long data_block_offset(const Vfs *vfs, int32_t block_num) {
    return (long)vfs->sb.data_start_address + (long)block_num * (long)vfs->sb.cluster_size;
}

static int ptrs_per_cluster(const Vfs *vfs) {
    return (int)(vfs->sb.cluster_size / (int)sizeof(int32_t));
}

static int read_indirect_table(Vfs *vfs, int32_t indir_block, int32_t *out_ptrs, int count) {
    FILE *fp = vfs_fp(vfs);
    long off = data_block_offset(vfs, indir_block);
    if (fseek(fp, off, SEEK_SET) != 0) return -1;
    if (fread(out_ptrs, sizeof(int32_t), (size_t)count, fp) != (size_t)count) return -1;
    return 0;
}

static int write_indirect_table(Vfs *vfs, int32_t indir_block, const int32_t *ptrs, int count) {
    FILE *fp = vfs_fp(vfs);
    long off = data_block_offset(vfs, indir_block);
    if (fseek(fp, off, SEEK_SET) != 0) return -1;

    if (fwrite(ptrs, sizeof(int32_t), (size_t)count, fp) != (size_t)count) return -1;

    // doplň zbytek clusteru nulama (čistota)
    int written_bytes = count * (int)sizeof(int32_t);
    int left = (int)vfs->sb.cluster_size - written_bytes;
    if (left > 0) {
        static unsigned char zeros[4096];
        while (left > 0) {
            int w = left > (int)sizeof(zeros) ? (int)sizeof(zeros) : left;
            fwrite(zeros, 1, (size_t)w, fp);
            left -= w;
        }
    }

    fflush(fp);
    return 0;
}

static int alloc_inode(Vfs *vfs, int32_t *out_ino) {
    int32_t inode_count = inode_count_guess(vfs);
    int32_t ino = 0;
    if (bitmap_find_free(vfs, vfs->sb.bitmapi_start_address, inode_count, &ino) != 0) return -1;
    if (bitmap_set(vfs, vfs->sb.bitmapi_start_address, ino, 1) != 0) return -1;
    *out_ino = ino;
    return 0;
}

static int alloc_block(Vfs *vfs, int32_t *out_blk) {
    int32_t blk = 0;
    if (bitmap_find_free(vfs, vfs->sb.bitmap_start_address, vfs->sb.cluster_count, &blk) != 0) return -1;
    if (bitmap_set(vfs, vfs->sb.bitmap_start_address, blk, 1) != 0) return -1;
    *out_blk = blk;
    return 0;
}

static void init_file_inode(struct pseudo_inode *ino, int32_t id, int32_t size) {
    memset(ino, 0, sizeof(*ino));
    ino->nodeid = id;
    ino->isDirectory = false;
    ino->references = 1;
    ino->file_size = size;

    ino->direct1 = VFS_PTR_NONE;
    ino->direct2 = VFS_PTR_NONE;
    ino->direct3 = VFS_PTR_NONE;
    ino->direct4 = VFS_PTR_NONE;
    ino->direct5 = VFS_PTR_NONE;

    ino->indirect1 = VFS_PTR_NONE;
    ino->indirect2 = VFS_PTR_NONE; // u slinku bude VFS_SYMLINK_MARKER
}

static int write_cluster_padded(FILE *fp, const unsigned char *data, int32_t chunk, int32_t cluster_size) {
    if (chunk > 0) {
        if (fwrite(data, 1, (size_t)chunk, fp) != (size_t)chunk) return -1;
    }
    if (chunk < cluster_size) {
        static unsigned char zeros[4096];
        int32_t left = cluster_size - chunk;
        while (left > 0) {
            int32_t w = left > (int32_t)sizeof(zeros) ? (int32_t)sizeof(zeros) : left;
            if (fwrite(zeros, 1, (size_t)w, fp) != (size_t)w) return -1;
            left -= w;
        }
    }
    return 0;
}

int file_create_from_buffer(Vfs *vfs, int32_t parent_inode, const char *name,
                            const unsigned char *data, int32_t size) {
    (void)parent_inode;
    (void)name;

    if (!vfs || !vfs->fp || !name || size < 0) return -1;

    // alokuj inode
    int32_t ino_num = 0;
    if (alloc_inode(vfs, &ino_num) != 0) return -1;

    struct pseudo_inode fin;
    init_file_inode(&fin, ino_num, size);

    int32_t cs = vfs->sb.cluster_size;
    int32_t blocks_needed = (size == 0) ? 0 : ((size + cs - 1) / cs);

    int pp = ptrs_per_cluster(vfs);
    int32_t max_blocks = 5 + pp;

    if (blocks_needed > max_blocks) {
        bitmap_set(vfs, vfs->sb.bitmapi_start_address, ino_num, 0);
        return -2; // FILE TOO BIG
    }

    // 1) alokuj direct bloky
    int32_t direct[5] = { VFS_PTR_NONE, VFS_PTR_NONE, VFS_PTR_NONE, VFS_PTR_NONE, VFS_PTR_NONE };
    for (int i = 0; i < 5 && i < blocks_needed; i++) {
        if (alloc_block(vfs, &direct[i]) != 0) {
            for (int j = 0; j < i; j++) {
                if (direct[j] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, direct[j], 0);
            }
            bitmap_set(vfs, vfs->sb.bitmapi_start_address, ino_num, 0);
            return -1;
        }
    }

    // 2) pokud je potřeba, alokuj nepřímý blok + datové bloky pro indirect
    int extra = blocks_needed - 5;
    int32_t indir_block = VFS_PTR_NONE;
    int32_t *indir_ptrs = NULL;

    if (extra > 0) {
        if (alloc_block(vfs, &indir_block) != 0) {
            for (int j = 0; j < 5; j++) if (direct[j] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, direct[j], 0);
            bitmap_set(vfs, vfs->sb.bitmapi_start_address, ino_num, 0);
            return -1;
        }

        indir_ptrs = (int32_t*)malloc((size_t)pp * sizeof(int32_t));
        if (!indir_ptrs) {
            for (int j = 0; j < 5; j++) if (direct[j] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, direct[j], 0);
            bitmap_set(vfs, vfs->sb.bitmap_start_address, indir_block, 0);
            bitmap_set(vfs, vfs->sb.bitmapi_start_address, ino_num, 0);
            return -1;
        }
        for (int i = 0; i < pp; i++) indir_ptrs[i] = VFS_PTR_NONE;

        for (int i = 0; i < extra; i++) {
            int32_t b = VFS_PTR_NONE;
            if (alloc_block(vfs, &b) != 0) {
                // rollback všechno
                for (int k = 0; k < 5; k++) if (direct[k] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, direct[k], 0);
                for (int k = 0; k < i; k++) if (indir_ptrs[k] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, indir_ptrs[k], 0);
                bitmap_set(vfs, vfs->sb.bitmap_start_address, indir_block, 0);
                bitmap_set(vfs, vfs->sb.bitmapi_start_address, ino_num, 0);
                free(indir_ptrs);
                return -1;
            }
            indir_ptrs[i] = b;
        }

        // zapiš tabulku odkazů do indir_block
        if (write_indirect_table(vfs, indir_block, indir_ptrs, pp) != 0) {
            // rollback alespoň bitmap (data už mohou být zapsaná později, ale bloky uvolníme)
            for (int k = 0; k < 5; k++) if (direct[k] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, direct[k], 0);
            for (int k = 0; k < extra; k++) if (indir_ptrs[k] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, indir_ptrs[k], 0);
            bitmap_set(vfs, vfs->sb.bitmap_start_address, indir_block, 0);
            bitmap_set(vfs, vfs->sb.bitmapi_start_address, ino_num, 0);
            free(indir_ptrs);
            return -1;
        }
    }

    // 3) zapiš data do direct + indirect bloků
    FILE *fp = vfs_fp(vfs);
    int32_t remaining = size;
    const unsigned char *p = data;

    // direct
    for (int i = 0; i < 5 && remaining > 0; i++) {
        if (direct[i] <= 0) break;
        long off = data_block_offset(vfs, direct[i]);
        if (fseek(fp, off, SEEK_SET) != 0) {
            if (indir_ptrs) free(indir_ptrs);
            return -1;
        }

        int32_t chunk = remaining > cs ? cs : remaining;
        if (write_cluster_padded(fp, p, chunk, cs) != 0) {
            if (indir_ptrs) free(indir_ptrs);
            return -1;
        }
        p += chunk;
        remaining -= chunk;
    }

    // indirect data
    if (remaining > 0 && extra > 0) {
        for (int i = 0; i < extra && remaining > 0; i++) {
            int32_t b = indir_ptrs[i];
            if (b <= 0) { if (indir_ptrs) free(indir_ptrs); return -1; }

            long off = data_block_offset(vfs, b);
            if (fseek(fp, off, SEEK_SET) != 0) { if (indir_ptrs) free(indir_ptrs); return -1; }

            int32_t chunk = remaining > cs ? cs : remaining;
            if (write_cluster_padded(fp, p, chunk, cs) != 0) { if (indir_ptrs) free(indir_ptrs); return -1; }
            p += chunk;
            remaining -= chunk;
        }
    }

    fflush(fp);

    // 4) nastav odkazy v inode
    fin.direct1 = direct[0];
    fin.direct2 = direct[1];
    fin.direct3 = direct[2];
    fin.direct4 = direct[3];
    fin.direct5 = direct[4];
    fin.indirect1 = indir_block;

    if (inode_write(vfs, ino_num, &fin) != 0) {
        if (indir_ptrs) free(indir_ptrs);
        return -1;
    }

    if (indir_ptrs) free(indir_ptrs);
    return ino_num;
}

int file_read_all(Vfs *vfs, int32_t file_inode, unsigned char **out_data, int32_t *out_size) {
    if (!vfs || !out_data || !out_size) return -1;

    struct pseudo_inode ino;
    if (inode_read(vfs, file_inode, &ino) != 0) return -1;
    if (ino.isDirectory) return -1;

    int32_t size = ino.file_size;
    *out_size = size;

    unsigned char *buf = NULL;
    if (size > 0) {
        buf = (unsigned char*)malloc((size_t)size);
        if (!buf) return -1;
    } else {
        buf = (unsigned char*)malloc(1);
        if (!buf) return -1;
        buf[0] = 0;
    }

    int32_t cs = vfs->sb.cluster_size;
    int32_t blocks_needed = (size == 0) ? 0 : ((size + cs - 1) / cs);

    int pp = ptrs_per_cluster(vfs);
    int32_t max_blocks = 5 + pp;
    if (blocks_needed > max_blocks) { free(buf); return -1; }

    FILE *fp = vfs_fp(vfs);
    int32_t remaining = size;
    unsigned char *p = buf;

    // direct bloky
    int32_t direct[5] = { ino.direct1, ino.direct2, ino.direct3, ino.direct4, ino.direct5 };
    for (int i = 0; i < 5 && remaining > 0; i++) {
        if (direct[i] <= 0) break;

        long off = data_block_offset(vfs, direct[i]);
        if (fseek(fp, off, SEEK_SET) != 0) { free(buf); return -1; }

        int32_t chunk = remaining > cs ? cs : remaining;
        if (chunk > 0) {
            if (fread(p, 1, (size_t)chunk, fp) != (size_t)chunk) { free(buf); return -1; }
            p += chunk;
            remaining -= chunk;
        }
    }

    // indirect1 bloky
    int extra = blocks_needed - 5;
    if (remaining > 0 && extra > 0) {
        if (ino.indirect1 <= 0) { free(buf); return -1; }

        int32_t *ptrs = (int32_t*)malloc((size_t)pp * sizeof(int32_t));
        if (!ptrs) { free(buf); return -1; }

        if (read_indirect_table(vfs, ino.indirect1, ptrs, pp) != 0) { free(ptrs); free(buf); return -1; }

        for (int i = 0; i < extra && remaining > 0; i++) {
            int32_t b = ptrs[i];
            if (b <= 0) { free(ptrs); free(buf); return -1; }

            long off = data_block_offset(vfs, b);
            if (fseek(fp, off, SEEK_SET) != 0) { free(ptrs); free(buf); return -1; }

            int32_t chunk = remaining > cs ? cs : remaining;
            if (chunk > 0) {
                if (fread(p, 1, (size_t)chunk, fp) != (size_t)chunk) { free(ptrs); free(buf); return -1; }
                p += chunk;
                remaining -= chunk;
            }
        }

        free(ptrs);
    }

    *out_data = buf;
    return 0;
}

int file_delete_inode(Vfs *vfs, int32_t file_inode) {
    if (!vfs) return -1;

    struct pseudo_inode ino;
    if (inode_read(vfs, file_inode, &ino) != 0) return -1;
    if (ino.isDirectory) return -1;

    // direct bloky
    int32_t blocks[5] = { ino.direct1, ino.direct2, ino.direct3, ino.direct4, ino.direct5 };
    for (int i = 0; i < 5; i++) {
        if (blocks[i] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, blocks[i], 0);
    }

    // indirect1 blok + jeho data
    int pp = ptrs_per_cluster(vfs);
    if (ino.indirect1 > 0) {
        int32_t *ptrs = (int32_t*)malloc((size_t)pp * sizeof(int32_t));
        if (ptrs) {
            if (read_indirect_table(vfs, ino.indirect1, ptrs, pp) == 0) {
                for (int i = 0; i < pp; i++) {
                    if (ptrs[i] > 0) bitmap_set(vfs, vfs->sb.bitmap_start_address, ptrs[i], 0);
                }
            }
            free(ptrs);
        }
        bitmap_set(vfs, vfs->sb.bitmap_start_address, ino.indirect1, 0);
    }

    // vynuluj inode
    struct pseudo_inode z;
    memset(&z, 0, sizeof(z));
    inode_write(vfs, file_inode, &z);

    // uvolni inode v bitmapě
    bitmap_set(vfs, vfs->sb.bitmapi_start_address, file_inode, 0);
    return 0;
}

/* ------------------- SYMLINK PODPORA ------------------- */

int file_is_symlink(Vfs *vfs, int32_t inode_num, int *out_yes) {
    struct pseudo_inode ino;
    if (inode_read(vfs, inode_num, &ino) != 0) return -1;
    if (out_yes) *out_yes = (!ino.isDirectory && ino.indirect2 == VFS_SYMLINK_MARKER) ? 1 : 0;
    return 0;
}

int symlink_create(Vfs *vfs, int32_t parent_inode, const char *link_name, const char *target_abs_path) {
    (void)parent_inode;
    if (!target_abs_path) return -1;

    // symlink je soubor, jehož data = absolutní cesta targetu
    int32_t size = (int32_t)strlen(target_abs_path) + 1; // včetně '\0'

    int32_t inode_num = file_create_from_buffer(
        vfs, 0, link_name,
        (const unsigned char*)target_abs_path, size
    );
    if (inode_num < 0) return inode_num;

    // označ inode jako symlink markerem
    struct pseudo_inode ino;
    if (inode_read(vfs, inode_num, &ino) != 0) return -1;
    ino.indirect2 = VFS_SYMLINK_MARKER;
    if (inode_write(vfs, inode_num, &ino) != 0) return -1;
    return inode_num;
}

int symlink_read_target(Vfs *vfs, int32_t link_inode, char **out_target_abs) {
    if (!out_target_abs) return -1;
    *out_target_abs = NULL;

    struct pseudo_inode ino;
    if (inode_read(vfs, link_inode, &ino) != 0) return -1;
    if (ino.isDirectory || ino.indirect2 != VFS_SYMLINK_MARKER) return -1;

    unsigned char *data = NULL;
    int32_t size = 0;
    if (file_read_all(vfs, link_inode, &data, &size) != 0) return -1;

    if (size <= 0) { free(data); return -1; }
    data[size - 1] = 0; // pojistka NUL

    *out_target_abs = (char*)data; // caller free()
    return 0;
}

int vfs_follow_links(Vfs *vfs, int32_t inode_in, int32_t *out_inode) {
    int32_t cur = inode_in;

    for (int i = 0; i < 8; i++) {
        int yes = 0;
        if (file_is_symlink(vfs, cur, &yes) != 0) return -1;
        if (!yes) { *out_inode = cur; return 0; }

        char *target = NULL;
        if (symlink_read_target(vfs, cur, &target) != 0) return -1;

        int32_t next = 0;
        int rc = path_resolve(vfs, target, &next);
        free(target);
        if (rc != 0) return -1;

        cur = next;
    }

    return -1; // moc přesměrování / smyčka
}
