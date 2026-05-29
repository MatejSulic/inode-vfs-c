cmake_minimum_required(VERSION 3.16)
project(vfs_zos C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(vfs
    src/main.c
    src/util.c
    src/vfs/vfs_core.c
    src/vfs/vfs_format.c
    src/vfs/vfs_bitmap.c
    src/vfs/vfs_inode.c
    src/vfs/vfs_dir.c
    src/vfs/vfs_path.c
    src/vfs/vfs_file.c
    src/cli/command_parser.c
    src/cli/commands.c
    src/cli/commands_files.c
    src/cli/commands_more.c
)

target_include_directories(vfs PRIVATE
    src
    src/vfs
    src/cli
)

target_compile_options(vfs PRIVATE -Wall -Wextra -Wpedantic)

target_compile_definitions(vfs PRIVATE _POSIX_C_SOURCE=200809L)
