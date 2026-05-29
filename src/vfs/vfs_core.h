#ifndef VFS_CORE_H
#define VFS_CORE_H

#include "vfs.h"
#include <stdio.h>

/**
 * Otevře (nebo vytvoří) soubor reprezentující VFS a inicializuje strukturu Vfs.
 * 
 * Args:
 *   vfs: výstupní kontext.
 *   filename: cesta k souboru s VFS obrazem.
 * Returns:
 *   0 při úspěchu, -1 při chybě otevření/vytvoření.
    */  

int vfs_open(Vfs *vfs, const char *filename);

/**
 * Uzavře VFS a uvolní zdroje.
 * 
 * Args:
 *   vfs: kontext.
 */
void vfs_close(Vfs *vfs);

/**
 * Zjistí, zda je VFS naformátováno (platný superblock).
 * 
 * Args:
 *   vfs: kontext.
 * Returns:
 *   true pokud je naformátováno, false jinak.
 */

bool vfs_is_formatted(const Vfs *vfs);

/**
 * Načte superblock z offsetu 0.
 * 
 * Args:
 *   vfs: kontext.
 * Returns:
 *   0 při úspěchu, -1 při chybě (neotevřeno/krátké čtení).
 */
int vfs_read_superblock(Vfs *vfs);

/**
 * Zapíše superblock na offset 0.
 * 
 * Args:
 *   vfs: kontext.
 * Returns:
 *   0 při úspěchu, -1 při chybě
 */
int vfs_write_superblock(Vfs *vfs);


/**
 * Vrátí FILE* z Vfs struktury.
 * 
 * Args:
 *   vfs: kontext.
 * Returns:
 *   FILE* nebo NULL pokud není otevřeno.
 */
FILE *vfs_fp(Vfs *vfs);

#endif

