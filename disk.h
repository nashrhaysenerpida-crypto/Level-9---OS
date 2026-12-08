
#ifndef DISK_H
#define DISK_H

#define ATA_PRIMARY_IO 0x1F0
#define ATA_PRIMARY_CONTROL 0x3F6

void disk_init(void);
int disk_identify(void);
int disk_is_present(void);

unsigned int disk_get_sector_count(void);

#endif
