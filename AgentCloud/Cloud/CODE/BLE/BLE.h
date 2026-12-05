#ifndef __BLE_H__
#define __BLE_H__

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"    

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

#include "host/ble_hs.h"
#include "host/ble_gap.h"   
#include "host/ble_gatt.h"
#include "os/os_mbuf.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "esp_nimble_hci.h"
#include "esp_bt.h"
//#include "esp_bt_main.h"
#include "store/config/ble_store_config.h"

void H_BLE_Init(void);
void H_BLE_Send_Str(char *str);
void H_BLE_RECV_Handle(uint8_t *data, uint16_t len);

#endif
