#ifndef I2S_H
#define I2S_H

#include "driver/i2s_std.h"
#define TAG  "I2S"
//I2S
#define   I2S_SD   25
#define   I2S_BCK  26
#define   I2S_WS   27


i2s_chan_handle_t I2S_Init(void);

#endif