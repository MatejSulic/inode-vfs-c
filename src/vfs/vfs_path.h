#ifndef VFS_PATH_H
#define VFS_PATH_H

#include "vfs.h"
#include <stdint.h>
/**
 * Převede cestu (absolutní i relativní) na číslo i-uzlu cílové položky.
 * 
 * Args:
 *   vfs: kontext (obsahuje cwd).
 *   path: vstupní cesta.
 *   out_inode_num: výstupní inode.
 * Returns:
 *   0 při úspěchu, -1 pokud cesta neexistuje.
 */
int path_resolve(Vfs *vfs, const char *path, int32_t *out_inode_num);
/**
 * Najde rodičovský adresář a 8.3 jméno poslední komponenty.
 * 
 * Args:
 *   vfs: kontext.
 *   path: cesta na položku, kterou chceš vytvořit/mazat.
 *   out_parent_inode: inode rodiče.
 *   out_name: 12B jméno (8.3 + \0).
 * Returns:
 *   0 při úspěchu, -1 pokud část cesty neexistuje nebo je neplatná.

 */
int path_resolve_parent(Vfs *vfs, const char *path, int32_t *out_parent_inode, char out_name[12]);
/**
 * Sestaví absolutní cestu k inode (pro pwd nebo debug).
 * 
 * Args:
 *   vfs: kontext.
 *   inode_num: inode, který chceš vypsat.
 *   out_path: buffer velikosti VFS_PATH_MAX.
 * Returns:
 *   0 při úspěchu, -1 pokud nelze (např. chybné parent vazby).
 */
int path_build(Vfs *vfs, int32_t inode_num, char out_path[VFS_PATH_MAX]);

#endif
