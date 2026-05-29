#ifndef VFS_FORMAT_H
#define VFS_FORMAT_H

#include "vfs.h"
#include <stdint.h>
/**
 * Naformátuje (inicializuje) VFS do čistého stavu.
 * 
 * Args:
 *   vfs: otevřený kontext (fp musí být validní).
 *   disk_size_bytes: požadovaná velikost VFS souboru.
 * Returns:
 *   0 při úspěchu, -1 při chybě.
 */
int vfs_format(Vfs *vfs, int64_t disk_size_bytes);

#endif
