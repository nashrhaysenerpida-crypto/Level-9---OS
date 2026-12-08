#include "filesystem.h"

/*
 * Functions provided by kernel.c
 */
extern void print(char *text);
extern void print_number(int number);


/*
 * ==================================================
 * FILE SYSTEM STORAGE
 * ==================================================
 */

struct File file_table[MAX_FILES];

struct Directory directory_table[MAX_DIRECTORIES];

struct FileSystem filesystem;

unsigned char data_blocks[MAX_DATA_BLOCKS][MAX_FILE_SIZE];

int block_used[MAX_DATA_BLOCKS];

/*
 * OPEN FILE DESCRIPTOR TABLE
 */

struct OpenFile open_file_table[MAX_OPEN_FILES];


/*
 * ==================================================
 * STRING FUNCTIONS
 * ==================================================
 */

int fs_string_equals(char *a, char *b)
{
    int i = 0;

    while (a[i] != '\0' && b[i] != '\0')
    {
        if (a[i] != b[i])
            return 0;

        i++;
    }

    return a[i] == '\0' && b[i] == '\0';
}


void fs_copy_string(char *destination, char *source)
{
    int i = 0;

    while (source[i] != '\0' &&
           i < MAX_FILENAME - 1)
    {
        destination[i] = source[i];
        i++;
    }

    destination[i] = '\0';
}


int fs_string_length(char *text)
{
    int length = 0;

    while (text[length] != '\0')
        length++;

    return length;
}


/*
 * ==================================================
 * FILE SYSTEM INITIALIZATION
 * ==================================================
 */

void filesystem_init(void)
{
    int i;

    filesystem.total_blocks = MAX_DATA_BLOCKS;
    filesystem.free_blocks = MAX_DATA_BLOCKS;
    filesystem.file_count = 0;
    filesystem.directory_count = 0;


    for (i = 0; i < MAX_FILES; i++)
    {
        file_table[i].used = FILE_FREE;
        file_table[i].name[0] = '\0';
        file_table[i].size = 0;
        file_table[i].start_block = -1;
    }

    for (i = 0; i < MAX_DATA_BLOCKS; i++)
    {
        block_used[i] = 0;
    }

     for (i = 0; i < MAX_DIRECTORIES; i++)
    {
    directory_table[i].used = DIRECTORY_FREE;
    directory_table[i].name[0] = '\0';
    }

        // Initialize open file descriptors.
    for (i = 0; i < MAX_OPEN_FILES; i++)
    {
        open_file_table[i].used = 0;
        open_file_table[i].file_index = -1;
        open_file_table[i].position = 0;
    }
}


/*
 * ==================================================
 * FIND FILE
 * ==================================================
 */

int filesystem_find_file(char *name)
{
    int i;

    for (i = 0; i < MAX_FILES; i++)
    {
        if (file_table[i].used == FILE_USED)
        {
            if (fs_string_equals(
                    file_table[i].name,
                    name))
            {
                return i;
            }
        }
    }

    return -1;
}

int filesystem_find_directory(char *name)
{
    int i;

    for (i = 0; i < MAX_DIRECTORIES; i++)
    {
        if (directory_table[i].used == DIRECTORY_USED)
        {
            if (fs_string_equals(
                    directory_table[i].name,
                    name))
            {
                return i;
            }
        }
    }

    return -1;
}

/*
 * ==================================================
 * FIND FREE FILE ENTRY
 * ==================================================
 */

int filesystem_find_free_entry(void)
{
    int i;

    for (i = 0; i < MAX_FILES; i++)
    {
        if (file_table[i].used == FILE_FREE)
            return i;
    }

    return -1;
}

int filesystem_find_free_directory(void)
{
    int i;

    for (i = 0; i < MAX_DIRECTORIES; i++)
    {
        if (directory_table[i].used == DIRECTORY_FREE)
        {
            return i;
        }
    }

    return -1;
}

/*
 * ==================================================
 * FIND FREE DATA BLOCK
 * ==================================================
 */

int filesystem_find_free_block(void)
{
    int i;

    for (i = 0; i < MAX_DATA_BLOCKS; i++)
    {
        if (block_used[i] == 0)
            return i;
    }

    return -1;
}


/*
 * ==================================================
 * CREATE FILE
 * ==================================================
 */

int filesystem_create_quiet(char *name)
{
    int file_index;
    int block;

    if (name == 0 || name[0] == '\0')
        return -4;

    if (filesystem_find_file(name) != -1)
        return -1;                      /* already exists */

    file_index = filesystem_find_free_entry();

    if (file_index == -1)
        return -2;                      /* file table full */

    block = filesystem_find_free_block();

    if (block == -1)
        return -3;                      /* no free data blocks */

    file_table[file_index].used = FILE_USED;

    fs_copy_string(
        file_table[file_index].name,
        name
    );

    file_table[file_index].size = 0;
    file_table[file_index].start_block = block;

    data_blocks[block][0] = '\0';

    block_used[block] = 1;

    filesystem.file_count++;
    filesystem.free_blocks--;

    return 0;
}

int filesystem_create(char *name)
{
    int result = filesystem_create_quiet(name);

    if (result == -1)
    {
        print("\nFile already exists.\n");
        return -1;
    }

    if (result == -2)
    {
        print("\nFile table is full.\n");
        return -1;
    }

    if (result == -3)
    {
        print("\nNo free data blocks.\n");
        return -1;
    }

    if (result < 0)
    {
        print("\nInvalid file name.\n");
        return -1;
    }

    print("\nFile created: ");
    print(name);
    print("\n");

    return 0;
}


/*
 * ==================================================
 * DELETE FILE
 * ==================================================
 */

int filesystem_delete(char *name)
{
    int file_index;
    int block;

    file_index = filesystem_find_file(name);

    if (file_index == -1)
    {
        print("\nFile not found.\n");
        return -1;
    }

    /* FIX: close every descriptor that still refers to this file */
    {
        int fd_slot;

        for (fd_slot = 0; fd_slot < MAX_OPEN_FILES; fd_slot++)
        {
            if (open_file_table[fd_slot].used &&
                open_file_table[fd_slot].file_index == file_index)
            {
                open_file_table[fd_slot].used = 0;
                open_file_table[fd_slot].file_index = -1;
                open_file_table[fd_slot].position = 0;
            }
        }
    }

    block = file_table[file_index].start_block;

    if (block >= 0 &&
        block < MAX_DATA_BLOCKS)
    {
        block_used[block] = 0;
        filesystem.free_blocks++;
    }

    file_table[file_index].used = FILE_FREE;
    file_table[file_index].name[0] = '\0';
    file_table[file_index].size = 0;
    file_table[file_index].start_block = -1;

    filesystem.file_count--;

    print("\nFile deleted: ");
    print(name);
    print("\n");

    return 0;
}


/*
 * ==================================================
 * WRITE FILE
 * ==================================================
 */

int filesystem_write(char *name, char *data)
{
    int file_index;
    int block;
    int length;
    int i;

    file_index = filesystem_find_file(name);

    if (file_index == -1)
    {
        print("\nFile not found.\n");
        return -1;
    }

    length = fs_string_length(data);

    if (length >= MAX_FILE_SIZE)
    {
        print("\nFile is too large.\n");
        return -1;
    }

    block = file_table[file_index].start_block;

    for (i = 0; i < length; i++)
    {
        data_blocks[block][i] = data[i];
    }

    data_blocks[block][length] = '\0';

    file_table[file_index].size = length;

    print("\nFile written successfully.\n");

    return 0;
}


/*
 * ==================================================
 * READ FILE
 * ==================================================
 */

int filesystem_read(char *name)
{
    int file_index;
    int block;
    int i;

    file_index = filesystem_find_file(name);

    if (file_index == -1)
    {
        print("\nFile not found.\n");
        return -1;
    }

    block = file_table[file_index].start_block;

    print("\n");

    for (i = 0;
         i < file_table[file_index].size;
         i++)
    {
        char text[2];

        text[0] = data_blocks[block][i];
        text[1] = '\0';

        print(text);
    }

    print("\n");

    return 0;
}


/*
 * ==================================================
 * OPEN FILE
 * ==================================================
 */

int filesystem_open(char *name)
{
    int file_index;

    file_index = filesystem_find_file(name);

    if (file_index == -1)
    {
        print("\nFile not found.\n");
        return -1;
    }

    print("\nFile opened: ");
    print(name);
    print("\n");

    return 0;
}


/*
 * ==================================================
 * CLOSE FILE
 * ==================================================
 */

int filesystem_close(char *name)
{
    int file_index;

    file_index = filesystem_find_file(name);

    if (file_index == -1)
    {
        print("\nFile not found.\n");
        return -1;
    }

    print("\nFile closed: ");
    print(name);
    print("\n");

    return 0;
}

/*
 * ==================================================
 * OPEN FILE USING FILE DESCRIPTOR
 * ==================================================
 */

int filesystem_open_fd(char *name)
{
    int file_index;
    int i;

    if (name == 0)
        return -1;

    file_index = filesystem_find_file(name);

    if (file_index == -1)
        return -1;

    for (i = 0; i < MAX_OPEN_FILES; i++)
    {
        if (open_file_table[i].used == 0)
        {
            open_file_table[i].used = 1;
            open_file_table[i].file_index = file_index;
            open_file_table[i].position = 0;

            return FIRST_FILE_DESCRIPTOR + i;
        }
    }

    return -1;
}

/*
 * ==================================================
 * CLOSE FILE USING FILE DESCRIPTOR
 * ==================================================
 */

int filesystem_close_fd(int fd)
{
    int index;

    index = fd - FIRST_FILE_DESCRIPTOR;

    if (index < 0 || index >= MAX_OPEN_FILES)
        return -1;

    if (open_file_table[index].used == 0)
        return -1;

    open_file_table[index].used = 0;
    open_file_table[index].file_index = -1;
    open_file_table[index].position = 0;

    return 0;
}

/*
 * ==================================================
 * DIRECTORY
 * ==================================================
 */

void filesystem_list(void)
{
    int i;

    print("\nDirectory:\n");
    print("----------------------------------------\n");
    print("TYPE       NAME                 SIZE\n");
    print("----------------------------------------\n");

    /*
     * Display directories
     */

    for (i = 0; i < MAX_DIRECTORIES; i++)
    {
        if (directory_table[i].used == DIRECTORY_USED)
        {
            print("DIR        ");
            print(directory_table[i].name);
            print("\n");
        }
    }

    /*
     * Display files
     */

    for (i = 0; i < MAX_FILES; i++)
    {
        if (file_table[i].used == FILE_USED)
        {
            print("FILE       ");
            print(file_table[i].name);
            print("                 ");

            print_number(file_table[i].size);

            print("\n");
        }
    }

    print("----------------------------------------\n");
}

/*
 * ==================================================
 * DIRECTORY CREATION
 * ==================================================
 */

void filesystem_mkdir(char *name)
{
    int directory_index;

    if (filesystem_find_directory(name) != -1)
    {
        print("\nDirectory already exists.\n");
        return;
    }

    if (filesystem_find_file(name) != -1)
    {
        print("\nA file with that name already exists.\n");
        return;
    }

    directory_index =
        filesystem_find_free_directory();

    if (directory_index == -1)
    {
        print("\nDirectory table is full.\n");
        return;
    }

    directory_table[directory_index].used =
        DIRECTORY_USED;

    fs_copy_string(
        directory_table[directory_index].name,
        name
    );

    filesystem.directory_count++;

    print("\nDirectory created: ");
    print(name);
    print("\n");
}


/*
 * ==================================================
 * FILE SYSTEM INFORMATION
 * ==================================================
 */

void filesystem_info(void)
{
    print("\nFile System Information\n");
    print("-----------------------\n");

    print("Total Data Blocks: ");
    print_number(filesystem.total_blocks);
    print("\n");

    print("Free Data Blocks: ");
    print_number(filesystem.free_blocks);
    print("\n");

    print("Files: ");
    print_number(filesystem.file_count);
    print("\n");

    print("Directories: ");
    print_number(filesystem.directory_count);
    print("\n");
}


/*
 * ==================================================
 * READ / WRITE THROUGH A FILE DESCRIPTOR
 * (these make open()/close() actually useful)
 * ==================================================
 */

static struct OpenFile *filesystem_get_open(int fd)
{
    int index = fd - FIRST_FILE_DESCRIPTOR;

    if (index < 0 || index >= MAX_OPEN_FILES)
        return 0;

    if (!open_file_table[index].used)
        return 0;

    return &open_file_table[index];
}

int filesystem_fd_write(int fd, char *data, int length)
{
    struct OpenFile *open_file = filesystem_get_open(fd);
    struct File *file;
    int block;
    int i;

    if (open_file == 0 || length < 0)
        return -1;

    file = &file_table[open_file->file_index];

    if (file->used != FILE_USED)
        return -1;

    /* keep room for the terminating '\0' */
    if (open_file->position + length >= MAX_FILE_SIZE)
        return -1;

    block = file->start_block;

    for (i = 0; i < length; i++)
        data_blocks[block][open_file->position + i] = (unsigned char)data[i];

    open_file->position += length;

    if (open_file->position > file->size)
        file->size = open_file->position;

    data_blocks[block][file->size] = '\0';

    return length;
}

int filesystem_fd_read(int fd, char *buffer, int size)
{
    struct OpenFile *open_file = filesystem_get_open(fd);
    struct File *file;
    int block;
    int count = 0;

    if (open_file == 0 || size <= 0)
        return -1;

    file = &file_table[open_file->file_index];

    if (file->used != FILE_USED)
        return -1;

    block = file->start_block;

    /* leave one byte for a terminating '\0' */
    while (count < size - 1 &&
           open_file->position < file->size)
    {
        buffer[count] = (char)data_blocks[block][open_file->position];
        open_file->position++;
        count++;
    }

    buffer[count] = '\0';

    return count;
}
