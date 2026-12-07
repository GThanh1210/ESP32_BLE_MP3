#ifndef SD_CARD_H
#define SD_CARD_H

//SPI SD_Card
#define   SPI_CS   5
#define   SPI_CLK  18
#define   SPI_MISO 19
#define   SPI_MOSI 23 

#define MOUNT_POINT  "/sdcard"

void SPI_Init(void);

#endif