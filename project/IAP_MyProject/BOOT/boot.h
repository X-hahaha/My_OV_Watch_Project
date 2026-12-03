#ifndef __BOOT_H__
#define __BOOT_H__

#include "main.h"
#define META_ADDR   0x08008000U
#define BOOT_MAGIC  0x4F564941U   /* "OVIA" */
#define APP_ADDR 0x0800C000U
#define FLASH_HIGH_ADDR 0x08080000U
typedef struct 
{ 
    uint32_t magic, boot_req, app_len, app_crc, ver; 
} BootMeta_t;

void IAP_Mode(void);
void Boot_JumpToApp(void);
uint8_t App_Valid(void);
#endif

