#ifndef VFS_DIR_H
#define VFS_DIR_H

#include "vfs.h"
#include <stdint.h>
#include <stdbool.h>


/**
 * Načte obsah adresáře z jeho prvního datového bloku (direct1).
 * 
 * Args:
 *   vfs: kontext.
 *   dir: inode adresáře.
 *   items: buffer pro položky.
 *   max_items: max položek k načtení.
 *   out_count: kolik z načtených položek má inode != 0.
 * Returns:
 *   Počet načtených položek (může být < max_items), nebo -1 při chybě.
 */
int dir_read_first_cluster(Vfs *vfs, const struct pseudo_inode *dir, struct directory_item *items, int max_items, int *out_count);
/**
 * Najde položku v adresáři podle jména* 
 * Args:
 *   vfs: kontext.
 *   dir_inode_num: inode číslo adresáře.
 *   name: jméno hledané položky.
 *   out_inode_num: výstupní inode číslo nalezené položky.
 * Returns:
 *   0 při úspěchu, -1 pokud nenalezeno nebo chyba.
 */
int dir_find(Vfs *vfs, int32_t dir_inode_num, const char *name, int32_t *out_inode_num);


/**
 * Přidá novou directory_item do prvního clusteru adresáře.
 * 
 * Args:
 *   vfs: kontext.
 *   dir_inode_num: inode adresáře.
 *   name: jméno položky.
 *   inode_num_to_add: inode cíle.
 * Returns:
 *   0 při úspěchu, -2 když už existuje, -1 při chybě (např. plný cluster).
 */
int dir_add(Vfs *vfs, int32_t dir_inode_num, const char *name, int32_t inode_num_to_add);

/**
 * Odebere položku z adresáře (vynuluje inode a jméno).
 * 
 * Args:
 *   vfs: kontext.
 *   dir_inode_num: inode adresáře.
 *   name: jméno položky.
 * Returns:
 *   0 při úspěchu, -1 když neexistuje nebo při chybě.
 */
int dir_remove(Vfs *vfs, int32_t dir_inode_num, const char *name);
/**
 * Zkontroluje, jestli adresář obsahuje něco jiného než "." a "..".
 * 
 * Args:
 *   vfs: kontext.
 *   dir_inode_num: inode adresáře.
 * Returns:
 *   true pokud je prázdný, jinak false.
 */
bool dir_is_empty(Vfs *vfs, int32_t dir_inode_num);
/**
 * Přejmenuje položku v jednom adresáři (přepíše item_name), pomocná pro mv.
 * 
 * Args:
 *   vfs: kontext.
 *   dir_inode_num: inode adresáře.
 *   oldname: staré jméno.
 *   newname: nové jméno.
 * Returns:
 *   0 při úspěchu, -2 když newname už existuje, -1 při chybě.

 */
int dir_rename(Vfs *vfs, int32_t dir_inode_num, const char *oldname, const char *newname);


#endif
