#ifndef UTIL_H
#define UTIL_H

#include <stdint.h>
#include <stddef.h>
/**
 * Převede řetězec typu "600MB", "64KB", "1024" na počet bytů.
 * 
 * Args:
 *   size_str: vstupní text s číslem a volitelnou jednotkou (B/KB/MB/GB).
 * Returns:
 *   Počet bytů (>=0) při úspěchu, -1 při chybě formátu/overflow.
*/
int64_t parse_size_to_bytes(const char *size_str);

/**
 * Normalizuje název souboru do 8+3 formátu (11 znaků) + \0.
 * 
 * Args:
 *   out: buffer délky 12 (výstup).
 *   name: původní název (může obsahovat tečku).
 *
 **/
void name_to_83(char out[12], const char *name);

#endif
