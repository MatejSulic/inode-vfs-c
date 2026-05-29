#ifndef COMMANDS_FILES_H
#define COMMANDS_FILES_H




/**
 * Pomocná funkce: načte celý hostitelský soubor do bufferu (malloc).
 * 
 * Returns:
 * 0 při úspěchu, -1 při chybě (fopen/fread/malloc).
 *
 * 
 */
static int read_host_file(const char *path, unsigned char **out_data, int32_t *out_size);


/**
 * Zkopíruje soubor z hostitelského OS (s1) do VFS na cestu (s2).
 * Funkce nic nevrací, výsledek hlásí přes stdout: OK / FILE NOT FOUND / PATH NOT FOUND / EXIST / FILE TOO BIG.
 *Args:
 * argc: Počet tokenů příkazu (očekává 3: incp, s1, s2)
 * argv: Tokeny (argv[1] = host path, argv[2] = vfs path)
 *
 * Returns:
 * - FILE NOT FOUND: host soubor argv[1] nejde otevřít/číst (fopen/fread fail)
 * - PATH NOT FOUND: cílová cesta ve VFS neexistuje nebo selže vytvoření/zápis
 * - EXIST: v cílovém adresáři už položka existuje
 * - FILE TOO BIG: file_create_from_buffer vrátil -2 (přesah limitu: > 5 direct bloků)
 * - OK: úspěch
 */
void cmd_incp(int argc, char **argv);

/**
 * Vypíše obsah textového souboru z VFS na stdout.
 * Automaticky následuje symbolické odkazy (slink) přes vfs_follow_links().
 *Args:
 * argc Očekává 2 (cat, s1)
 * argv argv[1] = cesta ve VFS
 *
 * Returns:
 * - FILE NOT FOUND: cesta neexistuje / je to adresář / nejde číst obsah / chyba při follow slink
 */
void cmd_cat(int argc, char **argv);

/**
 * Smaže soubor ve VFS (odebere položku z adresáře + uvolní inode a bloky).
 *Args:
 * argc Očekává 2 (rm, s1)
 * argv argv[1] = cesta ve VFS
 *
 * Returns:
 * - FILE NOT FOUND: cesta neexistuje / je to adresář / selže odstranění entry nebo uvolnění inode
 * - OK: úspěch
 */
void cmd_rm(int argc, char **argv);



#endif
