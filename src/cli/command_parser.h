#ifndef COMMAND_PARSER_H
#define COMMAND_PARSER_H

#define MAX_TOKENS 10
#define MAX_COMMAND_LENGTH 256

typedef void (*CommandHandler)(int argc, char **argv);

typedef struct {
    const char *name;
    int required_args; // -1 = variadic (např. ls 0/1)
    CommandHandler handler;
} CommandEntry;

typedef struct {
    char *tokens[MAX_TOKENS];
    int count;
} CommandTokens;
/**
 * Rozseká vstupní řádek na tokeny oddělené whitespace.
 * 
 * Args:
 *   input: řádek (bude modifikován pomocí strtok_r).
 * Returns:
 *   Struktura CommandTokens: pole tokenů + count.
 * Proč:
 *   Jednoduchý parser pro interaktivní shell a load.
 */

CommandTokens parse_command(char *input);

/**
 * Najde handler příkazu v command_table a zavolá ho.
 * 
 * Args:
 *   token_count: počet tokenů.
 *   tokens: tokeny, kde tokens[0] je název příkazu.
 * Returns:
 *   Nic.
 * Proč:
 *   Odděluje parsing od dispatch logiky + kontroluje počet argumentů.
 */
void execute_command(int token_count, char **tokens);

#endif
