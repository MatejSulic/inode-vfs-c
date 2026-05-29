#ifndef VFS_H
#define VFS_H

#include <stdint.h>
#include <stdbool.h>

#define VFS_SIGNATURE "SULIC"   
#define VFS_DESC      "VFS for ZOS semestralka"

#define MAX_NAME_8_3  12       // 8+3 + '\0'
#define VFS_PATH_MAX  4096
#define VFS_FILENAME_MAX 512



// 0 = volno/reserved (důležité pro bitmap a pro ID_ITEM_FREE)
#define VFS_FREE_ID   0
#define VFS_PTR_NONE  (-1)

// Default cluster size (můžeš změnit, format to respektuje)
#define VFS_CLUSTER_SIZE 4096
#define VFS_MIN_DISK_SIZE (32 * (int64_t)VFS_CLUSTER_SIZE)

#define VFS_SYMLINK_MARKER (-2)


// Superblock (podle zadání)
struct superblock {
    char signature[9];
    char volume_descriptor[251];
    int32_t disk_size;
    int32_t cluster_size;
    int32_t cluster_count;
    int32_t bitmapi_start_address;
    int32_t bitmap_start_address;
    int32_t inode_start_address;
    int32_t data_start_address;
};

// inode (podle zadání)
struct pseudo_inode {
    int32_t nodeid;       // pokud nodeid==0 -> volné
    bool    isDirectory;
    int8_t  references;
    int32_t file_size;
    int32_t direct1;
    int32_t direct2;
    int32_t direct3;
    int32_t direct4;
    int32_t direct5;
    int32_t indirect1;
    int32_t indirect2;
};

struct directory_item {
    int32_t inode;            // inode číslo
    char    item_name[12];    // 8+3+'\0'
};

typedef struct {

    char filename[VFS_FILENAME_MAX];

    // otevřený soubor FS
    void *fp;

    // cached superblock
    struct superblock sb;

    // runtime stav
    int32_t cwd_inode;                 // aktuální adresář inode
    char    cwd_path[VFS_PATH_MAX];    // textová cesta pro pwd
    
} Vfs;

#endif
