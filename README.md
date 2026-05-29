# VFS — Virtual File System in C

> A Unix-like file system built from scratch inside a single binary file, with a shell-style CLI to interact with it.

---

## Description

This is a semester project for the ZOS (Operating Systems) course. It implements a simplified inode-based virtual file system stored entirely within a regular host file that acts as a virtual disk. The goal was to understand how real filesystems work under the hood — not to use one, but to build one.

The project implements the full lifecycle of a filesystem: formatting a disk image, managing free space with bitmaps, navigating a directory tree, reading and writing files across multiple data blocks, and creating symbolic links.

---

## Tech Stack

![C](https://img.shields.io/badge/C-C11-blue?logo=c&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.16-064F8C?logo=cmake&logoColor=white)
![POSIX](https://img.shields.io/badge/API-POSIX_2008-lightgrey)
![Platform](https://img.shields.io/badge/Platform-Linux-FCC624?logo=linux&logoColor=black)

| What | Details |
|------|---------|
| Language | C (C11 standard, strict: `-Wall -Wextra -Wpedantic`) |
| Build system | CMake 3.16+ |
| Dependencies | None — pure standard C library + POSIX |
| Disk layout | Superblock → inode bitmap → data bitmap → inode table → data clusters |
| Cluster size | 4096 bytes |
| Filename format | 8.3 (FAT-style, max 11 chars + null) |

---

## Features

- **Format a virtual disk** — initializes the superblock, bitmaps, inode table, and root directory inside a single binary file
- **Directory operations** — `mkdir`, `rmdir`, `cd`, `ls`, `pwd`
- **File operations** — `cat`, `rm`, `cp` (within VFS), `mv` (rename or cross-directory move)
- **Import / export files** — `incp` copies a host file into the VFS; `outcp` extracts a VFS file back to the host
- **Symbolic links** — `slink` creates a symlink; `cat`, `cp`, and `outcp` transparently follow symlink chains
- **Filesystem stats** — `statfs` shows used/free inodes and data blocks
- **Inode info** — `info` prints a file's size, inode number, direct and indirect block pointers, and symlink target
- **Batch execution** — `load` reads a text file of commands and runs them line by line
- **Indirect block addressing** — files use up to 5 direct + 2 indirect block pointers to support larger files
- **Bitmap-based free space tracking** — separate bitmaps for inodes and data blocks

---

## Screenshots

This is a CLI application — no GUI. Below is an example session:

```
$ ./vfs my_disk.img
> format 10MB
OK
> mkdir /docs
OK
> incp /home/user/notes.txt /docs/notes.txt
OK
> ls /docs
FILE: notes.txt
> info /docs/notes.txt
/docs/notes.txt - 512 B - i-uzel 3 - priame odkazy 2, -1, -1, -1, -1
> cat /docs/notes.txt
Hello from the VFS!
> slink /docs/notes.txt /link
OK
> cat /link
Hello from the VFS!
> statfs
Signature: SULIC
Disk Size: 10485760 B
Cluster Size: 4096 B
Used blocks: 3
Free blocks: 2557
Used inodes: 3
Free inodes: 637
OK
> exit
```

> → Add your terminal screenshots to the `/screenshots` folder
>
> ![App screenshot](screenshots/main.png)

---

## Getting Started

### Requirements

- GCC or Clang with C11 support
- CMake 3.16+
- Linux (uses POSIX file I/O)

### Build

```bash
# Clone the repo
git clone https://github.com/MatejSulic/inode-vfs-c.git
cd inode-vfs-c

# Configure and build
cmake -B build
cmake --build build

# The binary ends up at:
./build/vfs
```

### Run

```bash
# Pass a path to a disk image file (will be created if it doesn't exist)
./build/vfs my_disk.img

# Once inside the shell, format it first:
> format 10MB
OK

# Then use it like a mini filesystem
> mkdir /home
> incp /etc/hostname /home/hostname.txt
> cat /home/hostname.txt
```

### Supported size suffixes for `format`

| Input | Meaning |
|-------|---------|
| `1024` | 1024 bytes |
| `1KB` | 1024 bytes |
| `10MB` | 10 × 1024² bytes |
| `1GB` | 1 × 1024³ bytes |

Minimum disk size is 32 clusters (128 KB).

---

## Project Structure

The code is split into two separate layers — the filesystem (`src/vfs/`) and the CLI (`src/cli/`). The filesystem layer knows nothing about the CLI; the CLI layer calls into the filesystem. This separation means the CLI could theoretically be replaced with anything else (a GUI, a network protocol, automated tests) without touching the filesystem code.

```
sulic_zos_sem/
├── src/
│   ├── main.c               # Entry point — opens the disk image, runs the REPL loop
│   ├── util.c/h             # Shared helpers: 8.3 filename conversion, size string parser
│   │
│   ├── vfs/                 # Filesystem layer — the actual VFS implementation, no CLI knowledge
│   │   ├── vfs.h            # Core structs: Vfs, superblock, pseudo_inode, directory_item
│   │   ├── vfs_core.c/h     # Open/close VFS, superblock read/write
│   │   ├── vfs_format.c/h   # Disk formatting — initializes all structures from scratch
│   │   ├── vfs_bitmap.c/h   # Bitmap operations: get, set, find_free — free space tracking
│   │   ├── vfs_inode.c/h    # Inode read/write
│   │   ├── vfs_dir.c/h      # Directory operations: find, add, remove, rename, is_empty
│   │   ├── vfs_file.c/h     # File read/write, block allocation, symlink create/read, delete
│   │   └── vfs_path.c/h     # Path resolution (absolute + relative), path builder, symlink follow
│   │
│   └── cli/                 # CLI layer — parses user input, calls into vfs/
│       ├── command_parser.c/h    # Tokenizes the input line, dispatches to command handlers
│       ├── commands.c/h          # Core commands: format, cd, ls, mkdir, rmdir, statfs, pwd
│       ├── commands_files.c/h    # File commands: incp, cat, rm
│       └── commands_more.c/h     # More commands: cp, mv, outcp, info, load, slink
│
├── docs/
│   ├── ZOS2025_SP_01.pdf         # Original assignment specification
│   └── ZOS_VFS_dokumentace.docx  # Project documentation
├── screenshots/                  # Terminal screenshots (add yours here)
├── build/                        # CMake build output (git-ignored)
└── CMakeLists.txt                # Build configuration
```

### Data flow

```
stdin
  └─▶ main.c
        └─▶ cli/command_parser.c    (tokenize input line)
              └─▶ cli/commands*.c   (command handler)
                    └─▶ vfs/*.c     (filesystem operations on the binary file)
                          └─▶ disk.img   (raw bytes on disk)
```

---

## What I Learned

- **Filesystems are just structured binary files.** The "disk" here is one `.img` file on the host. Understanding how a superblock, bitmaps, and inode tables lay out in raw bytes was the biggest mental shift.

- **Bitmap-based allocation is elegantly simple.** Finding a free inode or data block boils down to scanning a byte array and checking individual bits. It's fast and compact — easy to underestimate until you implement it yourself.

- **Indirect block addressing is where things get genuinely tricky.** Direct pointers are easy. An indirect block is a cluster whose content is an array of pointers to data clusters. Getting the math right for reads and writes across block boundaries took serious debugging.

- **Path resolution is more complex than it looks.** Supporting both absolute and relative paths, `.` and `..` traversal, and transparent symlink following requires careful state management.

- **The 8.3 filename limit forces you to think about constraints.** Real filesystems deal with character encoding, Unicode normalization, and case sensitivity. Here, just fitting a name into 11 bytes + null while keeping it human-readable was a useful exercise in working within tight constraints.

---

## Author

**Matěj Šulič**

| | |
|---|---|
| GitHub | [github.com/MatejSulic](https://github.com/MatejSulic) |
| LinkedIn | [linkedin.com/in/matej-sulic](https://linkedin.com/in/matej-sulic) |
| Email | sul.matej@gmail.com |

---

*Semester project — ZOS 2025, University of West Bohemia — Computer Science*
