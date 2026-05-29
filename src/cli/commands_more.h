#ifndef COMMANDS_MORE_H
#define COMMANDS_MORE_H



/**
 * Zkopíruje soubor z VFS (s1) do hostitelského OS (s2).
 * Následuje symbolické odkazy (slink) přes resolve_follow_file() -> vfs_follow_links().
 *Args:
 * argc: Očekává 3 (outcp, vfs_src, host_dst)
 * argv: argv[1] = cesta ve VFS, argv[2] = host path
 *
 * Returns:
 * - FILE NOT FOUND: zdroj ve VFS neexistuje / je to adresář / chyba při čtení / chyba při follow slink
 * - PATH NOT FOUND: nelze zapsat host file (fopen/fwrite fail) nebo špatná syntax
 * - OK: úspěch
 */
void cmd_outcp(int argc, char **argv);

/**
 * Vypíše informace o souboru/adresáři: velikost, číslo inode, přímé a nepřímé odkazy.
 * DŮLEŽITÉ: u info se schválně NEFOLLOWUJE slink, aby šlo poznat, že objekt je slink.
 *
 * argc: Očekává 2 (info, path)
 * argv: argv[1] = cesta ve VFS
 *
 * Returns:
 * - FILE NOT FOUND: cesta neexistuje nebo inode_read selže
 * - jinak vypíše řádek s info (a pro slink doplní "SLINK -> target")
 */
void cmd_info(int argc, char **argv);

/**
 * Načte textový soubor z hostitelského OS, kde je 1 příkaz na řádek,
 * a každý příkaz vykoná přes parse_command() + execute_command().
 *
 * argc: Očekává 2 (load, host_file)
 * argv: argv[1] = host path
 *
 * Returns:
 * - FILE NOT FOUND: host soubor nejde otevřít
 * - OK: po dojetí všech řádků
 */
void cmd_load(int argc, char **argv);

/**
 * Kopie souboru v rámci VFS: přečte celý obsah zdroje a vytvoří nový inode pro cíl.
 * Následuje slinky u zdroje (resolve_follow_file).
 *Args:
 * argc: Očekává 3 (cp, src, dst)
 * argv: argv[1] = src ve VFS, argv[2] = dst ve VFS
 *
 * Returns:
 * - FILE NOT FOUND: zdroj neexistuje / je adresář / nejde přečíst
 * - PATH NOT FOUND: cílová cesta neexistuje nebo selže vytvoření/zápis
 * - EXIST: dst už existuje
 * - FILE TOO BIG: create_from_buffer vrátil -2
 * - OK: úspěch
 */
void cmd_cp(int argc, char **argv);

/**
 * Přesun nebo přejmenování:
 * - pokud stejný parent adresář: dir_rename()
 * - jinak: dir_add() do cíle + dir_remove() ze zdroje (inode zůstává stejný)
 *Args:
 * argc: Očekává 3 (mv, src, dst)
 * argv: argv[1] = src ve VFS, argv[2] = dst ve VFS
 *
 * Returns:
 * - FILE NOT FOUND: src neexistuje (nebo nelze rozlišit parent)
 * - PATH NOT FOUND: dst cesta neexistuje nebo selže operace
 * - EXIST: dst už existuje
 * - OK: úspěch
 */
void cmd_mv(int argc, char **argv);

/**
 * Vytvoří symbolický link s názvem s2, který ukazuje na s1.
 * - target (s1) musí existovat (ověří path_resolve)
 * - ukládá se absolutní cesta targetu (když zadáš relativní, přilepí se na cwd_path)
 * Args:
 * argc: Očekává 3 (slink, target, linkname)
 * argv: argv[1] = target, argv[2] = link name (cesta ve VFS)
 *
 * Returns:
 * - FILE NOT FOUND: target neexistuje
 * - PATH NOT FOUND: neexistuje cílová cesta pro link nebo selže vytvoření
 * - EXIST: link už existuje
 * - OK: úspěch
 */
void cmd_slink(int argc, char **argv);


#endif
