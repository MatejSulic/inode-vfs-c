#include "vfs_core.h"
#include "commands.h"
#include "command_parser.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc != 2) {
        printf("Error: Invalid arguments\n");
        return 1;
    }

    if (vfs_open(&g_vfs, argv[1]) != 0) {
        printf("Error: Could not initialize filesystem\n");
        return 1;
    }

    char line[MAX_COMMAND_LENGTH];

    for (;;) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin)) break;

        // exit
        if (strncmp(line, "exit", 4) == 0 && (line[4] == '\n' || line[4] == '\0')) break;

        CommandTokens t = parse_command(line);
        execute_command(t.count, t.tokens);
    }

    vfs_close(&g_vfs);
    return 0;
}
