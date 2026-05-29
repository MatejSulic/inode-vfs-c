#ifndef VFS_BITMAP_H
#define VFS_BITMAP_H

#include "vfs.h"
#include <stdint.h>
/**
 * Vrátí hodnotu bitu v bitmapě (0/1).
 * 
 * Args:
 *   vfs: kontext.
 *   start_addr: začátek bitmapy v souboru.
 *   index: pořadí bitu.
 * Returns:
 *   0 nebo 1, -1 při chybě I/O.
 * Proč:
 *   Bitmapy řídí alokaci i-uzlů a datových bloků.
 */
int bitmap_get(Vfs *vfs, int32_t start_addr, int32_t index);
/**
 * Nastaví hodnotu bitu v bitmapě.
*  Args:
 *   vfs: kontext.
 *   start_addr: začátek bitmapy v souboru.
 *   index: pořadí bitu.
 *   value: nová hodnota (0/1).
 * Returns:
 *   0 při úspěchu, -1 při chybě I/O.
 */
int bitmap_set(Vfs *vfs, int32_t start_addr, int32_t index, int value);
/**
 * Najde první volný bit (0) v bitmapě.
 * 
 * Args:
 *   vfs: kontext.
 *   start_addr: začátek bitmapy v souboru.
 *   max_index: maximální index k prohledání.
 *   out_index: výstupní nalezený index.
 * Returns:
 *   0 při úspěchu, -1 při chybě I/O nebo když není volný bit.
 * Proč:
 *   Bitmapy řídí alokaci i-uzlů a datových bloků.
 */
int bitmap_find_free(Vfs *vfs, int32_t start_addr, int32_t max_index, int32_t *out_index);

#endif
