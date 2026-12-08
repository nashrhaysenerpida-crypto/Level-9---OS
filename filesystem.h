#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#define MAX_FILES 16
#define MAX_DIRECTORIES 8

#define MAX_FILENAME 32
#define MAX_FILE_SIZE 512
#define MAX_DATA_BLOCKS 32

#define MAX_OPEN_FILES 8
#define FIRST_FILE_DESCRIPTOR 3

#define FILE_FREE 0
#define FILE_USED 1

#define DIRECTORY_FREE 0
#define DIRECTORY_USED 1


/*
 * FILE TABLE
 */

struct File
{
    int used;
    char name[MAX_FILENAME];
    int size;
    int start_block;
};


/*
 * DIRECTORY TABLE
 */

struct Directory
{
    int used;
    char name[MAX_FILENAME];
};


/*
 * FILE SYSTEM INFORMATION
 */

struct FileSystem
{
    int total_blocks;
    int free_blocks;
    int file_count;
    int directory_count;
};

/*
 * OPEN FILE DESCRIPTOR
 */

struct OpenFile
{
    int used;
    int file_index;
    int position;
};

/*
 * FILE SYSTEM FUNCTIONS
 */

void filesystem_init(void);

int filesystem_create(char *name);
int filesystem_delete(char *name);

int filesystem_write(char *name, char *data);
int filesystem_read(char *name);

int filesystem_open(char *name);
int filesystem_close(char *name);

void filesystem_list(void);

void filesystem_mkdir(char *name);

void filesystem_info(void);

/*
 * FILE DESCRIPTOR FUNCTIONS
 */

int filesystem_open_fd(char *name);
int filesystem_close_fd(int fd);

/* Silent (no console output) kernel-side primitives used by system calls. */
int filesystem_find_file(char *name);
int filesystem_create_quiet(char *name);               /* 0 ok, <0 error */
int filesystem_fd_write(int fd, char *data, int length); /* bytes or -1    */
int filesystem_fd_read(int fd, char *buffer, int size);  /* bytes or -1    */

#endif