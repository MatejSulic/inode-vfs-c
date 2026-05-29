#include "util.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

int64_t parse_size_to_bytes(const char *size_str) {
    if (!size_str || !*size_str) return -1;

    char *endptr = NULL;
    long n = strtol(size_str, &endptr, 10);
    if (n <= 0) return -1;

    char unit = '\0';
    if (endptr && *endptr) unit = (char)toupper((unsigned char)*endptr);

    int64_t mul = 1024LL * 1024LL; // default MB
    if (unit == 'K') mul = 1024LL;
    else if (unit == 'M' || unit == '\0') mul = 1024LL * 1024LL;
    else if (unit == 'G') mul = 1024LL * 1024LL * 1024LL;
    else return -1;

    return (int64_t)n * mul;
}

void name_to_83(char out[12], const char *name) {
    // přesně 12 bytů, zbytek '\0'
    memset(out, 0, 12);
    if (!name) return;
    // max 11 znaků + '\0' (zadání)
    strncpy(out, name, 11);
    out[11] = '\0';
}
