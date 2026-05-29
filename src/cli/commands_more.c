#include "commands.h"
#include "vfs_path.h"
#include "vfs_dir.h"
#include "vfs_inode.h"
#include "vfs_file.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "command_parser.h"
#include "commands_more.h"

static int resolve_follow_file(const char *path, int32_t *out_inode) {
    int32_t ino = 0;
    if (path_resolve(&g_vfs, path, &ino) != 0) return -1;

    // follow symlink chain
    int32_t real = 0;
    if (vfs_follow_links(&g_vfs, ino, &real) != 0) return -1;

    *out_inode = real;
    return 0;
}

static int write_host_file(const char *path, const unsigned char *data, int32_t size) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    if (size > 0 && fwrite(data, 1, (size_t)size, fp) != (size_t)size) { fclose(fp); return -1; }
    fclose(fp);
    return 0;
}

/* ---------- outcp ---------- */
void cmd_outcp(int argc, char **argv) {
    // outcp vfs_src host_dst
    if (argc != 3) { printf("PATH NOT FOUND\n"); return; }

    int32_t inode = 0;
    if (resolve_follow_file(argv[1], &inode) != 0) { printf("FILE NOT FOUND\n"); return; }

    struct pseudo_inode ino;
    if (inode_read(&g_vfs, inode, &ino) != 0 || ino.isDirectory) { printf("FILE NOT FOUND\n"); return; }

    unsigned char *data = NULL;
    int32_t size = 0;
    if (file_read_all(&g_vfs, inode, &data, &size) != 0) { printf("FILE NOT FOUND\n"); return; }

    if (write_host_file(argv[2], data, size) != 0) { free(data); printf("PATH NOT FOUND\n"); return; }
    free(data);
    printf("OK\n");
}

/* ---------- info ---------- */
void cmd_info(int argc, char **argv) {
    if (argc != 2) { printf("FILE NOT FOUND\n"); return; }

    // info nemá následovat slink? zadání chce vidět že to je slink v ls/info.
    // Takže pro info: nejdřív zjisti inode z path (bez follow), a pak vypiš co je.
    int32_t inode = 0;
    if (path_resolve(&g_vfs, argv[1], &inode) != 0) { printf("FILE NOT FOUND\n"); return; }

    struct pseudo_inode ino;
    if (inode_read(&g_vfs, inode, &ino) != 0 || ino.nodeid == 0) { printf("FILE NOT FOUND\n"); return; }

    int islink = (!ino.isDirectory && ino.indirect2 == VFS_SYMLINK_MARKER);

    printf("%s - %d B - i-uzel %d - priame odkazy %d, %d, %d, %d, %d",
           argv[1], ino.file_size, inode,
           ino.direct1, ino.direct2, ino.direct3, ino.direct4, ino.direct5);

    if (ino.indirect1 != VFS_PTR_NONE || ino.indirect2 != VFS_PTR_NONE)
        printf(" - neprime %d, %d", ino.indirect1, ino.indirect2);

    if (islink) {
        char *t = NULL;
        if (symlink_read_target(&g_vfs, inode, &t) == 0) {
            printf(" - SLINK -> %s", t);
            free(t);
        } else {
            printf(" - SLINK");
        }
    }
    printf("\n");
}

/* ---------- load ---------- */
void cmd_load(int argc, char **argv) {
    // load host_file_with_commands
    if (argc != 2) { printf("FILE NOT FOUND\n"); return; }

    FILE *fp = fopen(argv[1], "r");
    if (!fp) { printf("FILE NOT FOUND\n"); return; }

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        // prázdný/whitespace řádky skip
        int onlyws = 1;
        for (char *p = line; *p; p++) {
            if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') { onlyws = 0; break; }
        }
        if (onlyws) continue;

        // reuse parser
        extern CommandTokens parse_command(char *input);
        extern void execute_command(int token_count, char **tokens);

        CommandTokens t = parse_command(line);
        execute_command(t.count, t.tokens);
    }

    fclose(fp);
    printf("OK\n");
}

/* ---------- cp (VFS -> VFS copy) ---------- */
void cmd_cp(int argc, char **argv) {
    // cp s1 s2
    if (argc != 3) { printf("PATH NOT FOUND\n"); return; }

    int32_t src_inode = 0;
    if (resolve_follow_file(argv[1], &src_inode) != 0) { printf("FILE NOT FOUND\n"); return; }

    struct pseudo_inode src;
    if (inode_read(&g_vfs, src_inode, &src) != 0 || src.isDirectory) { printf("FILE NOT FOUND\n"); return; }

    int32_t dst_parent = 0;
    char dst_name83[12];
    if (path_resolve_parent(&g_vfs, argv[2], &dst_parent, dst_name83) != 0) { printf("PATH NOT FOUND\n"); return; }

    int32_t existing = 0;
    if (dir_find(&g_vfs, dst_parent, dst_name83, &existing) == 0) { printf("EXIST\n"); return; }

    unsigned char *data = NULL;
    int32_t size = 0;
    if (file_read_all(&g_vfs, src_inode, &data, &size) != 0) { printf("FILE NOT FOUND\n"); return; }

    int32_t new_inode = file_create_from_buffer(&g_vfs, dst_parent, dst_name83, data, size);
    free(data);

    if (new_inode < 0) {
        if (new_inode == -2) printf("FILE TOO BIG\n");
        else printf("PATH NOT FOUND\n");
        return;
    }

    if (dir_add(&g_vfs, dst_parent, dst_name83, new_inode) != 0) {
        file_delete_inode(&g_vfs, new_inode);
        printf("PATH NOT FOUND\n");
        return;
    }

    printf("OK\n");
}

/* ---------- mv (rename/move) ---------- */
void cmd_mv(int argc, char **argv) {
    // mv s1 s2 (move or rename)
    if (argc != 3) { printf("PATH NOT FOUND\n"); return; }

    // src parent + name
    int32_t src_parent = 0;
    char src_name83[12];
    if (path_resolve_parent(&g_vfs, argv[1], &src_parent, src_name83) != 0) { printf("FILE NOT FOUND\n"); return; }

    int32_t src_inode = 0;
    if (dir_find(&g_vfs, src_parent, src_name83, &src_inode) != 0) { printf("FILE NOT FOUND\n"); return; }

    // dst parent + name
    int32_t dst_parent = 0;
    char dst_name83[12];
    if (path_resolve_parent(&g_vfs, argv[2], &dst_parent, dst_name83) != 0) { printf("PATH NOT FOUND\n"); return; }

    // dst exists?
    int32_t existing = 0;
    if (dir_find(&g_vfs, dst_parent, dst_name83, &existing) == 0) { printf("EXIST\n"); return; }

    // move within same parent = rename
    if (src_parent == dst_parent) {
        int rc = dir_rename(&g_vfs, src_parent, src_name83, dst_name83);
        if (rc == -2) { printf("EXIST\n"); return; }
        if (rc != 0) { printf("PATH NOT FOUND\n"); return; }
        printf("OK\n");
        return;
    }

    // cross-dir move: add new entry then remove old entry
    if (dir_add(&g_vfs, dst_parent, dst_name83, src_inode) != 0) { printf("PATH NOT FOUND\n"); return; }
    if (dir_remove(&g_vfs, src_parent, src_name83) != 0) { printf("PATH NOT FOUND\n"); return; }

    printf("OK\n");
}

/* ---------- slink ---------- */
void cmd_slink(int argc, char **argv) {
    // slink s1 s2 : create symlink named s2 -> s1
    if (argc != 3) { printf("PATH NOT FOUND\n"); return; }

    // target musí existovat
    int32_t target_inode = 0;
    if (path_resolve(&g_vfs, argv[1], &target_inode) != 0) {
        printf("FILE NOT FOUND\n");
        return;
    }

    // připrav absolutní target cestu:
    // - když už je absolutní, tak ji vezmeme přímo (nejrobustnější)
    // - když je relativní, přilepíme ji k cwd_path
    char abs_target[VFS_PATH_MAX];
    if (argv[1][0] == '/') {
        strncpy(abs_target, argv[1], sizeof(abs_target) - 1);
        abs_target[sizeof(abs_target) - 1] = 0;
    } else {
        // cwd + "/" + rel
        snprintf(abs_target, sizeof(abs_target), "%s%s%s",
                 g_vfs.cwd_path,
                 (strcmp(g_vfs.cwd_path, "/") == 0) ? "" : "/",
                 argv[1]);
    }

    // link parent + name
    int32_t parent = 0;
    char name83[12];
    if (path_resolve_parent(&g_vfs, argv[2], &parent, name83) != 0) {
        printf("PATH NOT FOUND\n");
        return;
    }

    int32_t existing = 0;
    if (dir_find(&g_vfs, parent, name83, &existing) == 0) {
        printf("EXIST\n");
        return;
    }

    int32_t link_inode = symlink_create(&g_vfs, parent, name83, abs_target);
    if (link_inode < 0) {
        printf("PATH NOT FOUND\n");
        return;
    }

    if (dir_add(&g_vfs, parent, name83, link_inode) != 0) {
        file_delete_inode(&g_vfs, link_inode);
        printf("PATH NOT FOUND\n");
        return;
    }

    printf("OK\n");
}
