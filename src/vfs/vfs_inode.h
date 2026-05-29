#ifndef VFS_INODE_H
#define VFS_INODE_H

#include "vfs.h"
#include <stdint.h>


/**
 * Načte i-uzel (pseudo_inode) podle čísla.
 * 
 * Args:
 *   vfs: kontext.
 *   inode_num: číslo i-uzlu (1..).
 *   out: výstupní struktura.
 * Returns:
 *   0 při úspěchu, -1 při chybě.
 */
int inode_read(Vfs *vfs, int32_t inode_num, struct pseudo_inode *out);

/**
 * Zapíše i-uzel (pseudo_inode) na pozici danou číslem.
 * 
 * Args:
 *   vfs: kontext.
 *   inode_num: číslo i-uzlu.
 *   in: data k zápisu.
 * Returns:
 *   0 při úspěchu, -1 při chybě.
 */
int inode_write(Vfs *vfs, int32_t inode_num, const struct pseudo_inode *in);

#endif
