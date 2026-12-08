#include "disk.h"

extern unsigned char inb(unsigned short port);
extern void outb(unsigned short port, unsigned char value);

static int disk_present = 0;
static unsigned int disk_sector_count = 0;

#define ATA_DATA       0x1F0
#define ATA_ERROR      0x1F1
#define ATA_SECTOR_CNT 0x1F2
#define ATA_LBA_LOW    0x1F3
#define ATA_LBA_MID    0x1F4
#define ATA_LBA_HIGH   0x1F5
#define ATA_DRIVE      0x1F6
#define ATA_STATUS     0x1F7
#define ATA_COMMAND    0x1F7

#define ATA_IDENTIFY   0xEC

#define ATA_BSY  0x80
#define ATA_DRQ  0x08
#define ATA_ERR  0x01

static inline unsigned short inw(unsigned short port)
{
    unsigned short result;

    __asm__ volatile (
        "inw %1, %0"
        : "=a"(result)
        : "Nd"(port)
    );

    return result;
}

static unsigned short ata_read_word(void)
{
    return inw(ATA_DATA);
}

void disk_init(void)
{
    disk_present = 0;
    disk_sector_count = 0;
}

int disk_identify(void)
{
    unsigned int timeout;
    unsigned char status;
    unsigned short identify_data[256];
    int i;

    disk_present = 0;
    disk_sector_count = 0;

    /* Select primary master */
    outb(ATA_DRIVE, 0xA0);

    /* Small delay */
    for (i = 0; i < 4; i++)
    {
        inb(ATA_STATUS);
    }

    outb(ATA_SECTOR_CNT, 0);
    outb(ATA_LBA_LOW, 0);
    outb(ATA_LBA_MID, 0);
    outb(ATA_LBA_HIGH, 0);

    /* Request IDENTIFY DEVICE */
    outb(ATA_COMMAND, ATA_IDENTIFY);

    status = inb(ATA_STATUS);

    if (status == 0)
        return 0;

    /* Wait for BSY to clear */
    timeout = 1000000;

    while (timeout > 0)
    {
        status = inb(ATA_STATUS);

        if (!(status & ATA_BSY))
            break;

        timeout--;
    }

    if (timeout == 0 || status == 0)
        return 0;

    /* Check whether this is an ATA device */
    if (inb(ATA_LBA_MID) != 0 ||
        inb(ATA_LBA_HIGH) != 0)
    {
        return 0;
    }

    /* Wait for data or error */
    timeout = 1000000;

    while (timeout > 0)
    {
        status = inb(ATA_STATUS);

        if (status & ATA_ERR)
        {
            (void)inb(ATA_ERROR);
            return 0;
        }

        if (status & ATA_DRQ)
            break;

        if (status == 0)
            return 0;

        timeout--;
    }

    if (!(status & ATA_DRQ))
        return 0;

    /* Read IDENTIFY DEVICE data */
    for (i = 0; i < 256; i++)
    {
        identify_data[i] = ata_read_word();
    }

    /* LBA28 sector count: words 60 and 61 */
    disk_sector_count =
        (unsigned int)identify_data[60] |
        ((unsigned int)identify_data[61] << 16);

    disk_present = 1;

    return 1;
}

int disk_is_present(void)
{
    return disk_present;
}

unsigned int disk_get_sector_count(void)
{
    return disk_sector_count;
}