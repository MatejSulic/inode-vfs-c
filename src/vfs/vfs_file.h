#ifndef VFS_FILE_H
#define VFS_FILE_H

#include "vfs.h"
#include <stdint.h>

// Vytvoří nový soubor (inode + datové bloky) a zapíše data.
// parent_inode: adresář, kam to vložíš
// name: 8.3 název (nebo normální string, uvnitř se převede)
int file_create_from_buffer(Vfs *vfs, int32_t parent_inode, const char *name,
                            const unsigned char *data, int32_t size);

// Načte celý soubor do bufferu (malloc) - caller free()
int file_read_all(Vfs *vfs, int32_t file_inode, unsigned char **out_data, int32_t *out_size);

// Smaže soubor (uvolní bloky + inode). Neřeší dir entry.
int file_delete_inode(Vfs *vfs, int32_t file_inode);

int file_is_symlink(Vfs *vfs, int32_t inode_num, int *out_yes);
int symlink_create(Vfs *vfs, int32_t parent_inode, const char *link_name, const char *target_abs_path);
int symlink_read_target(Vfs *vfs, int32_t link_inode, char **out_target_abs); // malloc, caller free
int vfs_follow_links(Vfs *vfs, int32_t inode_in, int32_t *out_inode); // resolve symlink chain


#endif
