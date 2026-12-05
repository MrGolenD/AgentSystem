#ifndef __WIFI_H__
#define __WIFI_H__


#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h" 


void H_Wifi_NVS_Init();

void H_Wifi_Sta_Init(void);


#endif
