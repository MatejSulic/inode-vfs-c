#include "command_parser.h"
#include "commands.h"
#include <string.h>
#include <stdio.h>

static const CommandEntry command_table[] = {
    {"format",  1, cmd_format},
    {"statfs",  0, cmd_statfs},
    {"pwd",     0, cmd_pwd},
    {"cd",      1, cmd_cd},
    {"ls",     -1, cmd_ls},     // 0 nebo 1 argument
    {"mkdir",   1, cmd_mkdir},
    {"rmdir",   1, cmd_rmdir},
    {"rm",   1, cmd_rm},
    {"cat",  1, cmd_cat},
    {"incp", 2, cmd_incp},
    {"cp",    2, cmd_cp},
    {"mv",    2, cmd_mv},
    {"info",  1, cmd_info},
    {"outcp", 2, cmd_outcp},
    {"load",  1, cmd_load},
    {"slink", 2, cmd_slink},

    {NULL, 0, NULL}
};

CommandTokens parse_command(char *input) {
    CommandTokens t = { .count = 0 };
    char *save = NULL;
    char *tok = strtok_r(input, " \t\r\n", &save);
    while (tok && t.count < MAX_TOKENS) {
        t.tokens[t.count++] = tok;
        tok = strtok_r(NULL, " \t\r\n", &save);
    }
    return t;
}

void execute_command(int token_count, char **tokens) {
    if (token_count == 0) return;

    const char *cmd = tokens[0];
    int argc = token_count;

    for (int i = 0; command_table[i].name; i++) {
        if (strcmp(cmd, command_table[i].name) == 0) {
            int req = command_table[i].required_args;
            int args_only = argc - 1;

            if (req >= 0 && args_only != req) {
                // syntax je "garantovaná", ale tohle je fajn guard
                printf("PATH NOT FOUND\n");
                return;
            }
            if (req == -1 && args_only > 1) {
                printf("PATH NOT FOUND\n");
                return;
            }

            command_table[i].handler(argc, tokens);
            return;
        }
    }

    printf("Unknown command: %s\n", cmd);
}
