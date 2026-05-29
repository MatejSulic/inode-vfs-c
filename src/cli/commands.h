#ifndef COMMANDS_H
#define COMMANDS_H

#include "vfs.h"

extern Vfs g_vfs;

void cmd_format(int argc, char **argv);
void cmd_statfs(int argc, char **argv);
void cmd_pwd(int argc, char **argv);
void cmd_cd(int argc, char **argv);
void cmd_ls(int argc, char **argv);
void cmd_mkdir(int argc, char **argv);
void cmd_rmdir(int argc, char **argv);
void cmd_incp(int argc, char **argv);
void cmd_cat(int argc, char **argv);
void cmd_rm(int argc, char **argv);
void cmd_cp(int argc, char **argv);
void cmd_mv(int argc, char **argv);
void cmd_outcp(int argc, char **argv);
void cmd_info(int argc, char **argv);
void cmd_load(int argc, char **argv);
void cmd_slink(int argc, char **argv);



// zatím stuby
void cmd_stub_notimpl(int argc, char **argv);

#endif
