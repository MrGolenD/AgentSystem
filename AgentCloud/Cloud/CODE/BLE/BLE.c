#include "BLE.h"
#include "Data.h"
#include "Debug.h"


/* 目标BLE名称 */
#define BLE_DEVICE_NAME      "Agent"
/* Service UUID */
#define BLE_SERVICE_UUID     0xFFF0
#define BLE_RX_UUID          0xFFF1
#define BLE_TX_UUID          0xFFF2

static const char *TAG = "BLE";
/* 本机地址类型 */
static uint8_t own_addr_type;
/* 对端地址 */
static ble_addr_t peer_addr;
/* 连接句柄 */
static uint16_t conn_handle;
/* TX句柄 */
static uint16_t tx_handle = 0;
/* RX句柄 */
static uint16_t rx_handle = 0;
/* RX CCCD句柄 */
static uint16_t rx_cccd_handle = 0;

static const ble_uuid16_t service_uuid =BLE_UUID16_INIT(BLE_SERVICE_UUID);

static void ble_start_scan(void);
static int ble_gap_event(struct ble_gap_event *event,void *arg);
void Send_Str(char *str);

//---------------------------接收处理部分---------------------------

extern H_Data_Chat_T Data_Chat;

#define BLE_BUF_SIZE        256
#define BLE_FRAME_END_STR   ";;;"
#define BLE_FRAME_END_LEN   3

// BLE接收拼接缓冲区
static char ble_buf[BLE_BUF_SIZE] = {0};
static uint16_t ble_buf_len = 0;

// 工具函数:从 src 中提取 key:"content" 里的 content 到 dest
static uint8_t Parse_Key_Value(char *dest, const char *src, const char *key, uint16_t max_len)
{
	char *start = strstr((char*)src, key);
	if(start == NULL) return 0;
	// 找到冒号后的双引号 "
	start = strstr(start, ":\"");
	if(start == NULL) return 0;
	start += 2; // 跳过 :"
	// 找到结束的双引号 "
	char *end = strstr(start, "\"");
	if(end == NULL) return 0;
	// 计算长度并拷贝
	uint16_t len = end - start;
	if(len > max_len - 1) len = max_len - 1;
	memset(dest, 0, max_len);
	memcpy(dest, (uint8_t*)start, len);
	return 1;
}

//处理接收到的数据
void H_BLE_Data_Handle(char *data,uint16_t len)
{
    // H_Debug("BLE: %s\n",data);
    Parse_Key_Value(Data_Chat.dust,data,"dust",sizeof(Data_Chat.dust));
    Parse_Key_Value(Data_Chat.temp,data,"temp",sizeof(Data_Chat.temp));
    Parse_Key_Value(Data_Chat.humi,data,"humi",sizeof(Data_Chat.humi));
    Parse_Key_Value(Data_Chat.fan,data,"fan",sizeof(Data_Chat.fan));
}

// 数据接收处理
void H_BLE_RECV_Handle(uint8_t *data, uint16_t len)
{
    uint16_t i;
    //对话中直接退出
    if(Data_Chat.is_IDLE!=0)
    {
        return;
    }
    if(data == NULL || len == 0)
    {
        return;
    }
    for(i = 0; i < len; i++)
    {
        // 缓冲区溢出保护
        if(ble_buf_len >= BLE_BUF_SIZE - 1)
        {
            memset(ble_buf, 0, sizeof(ble_buf));
            ble_buf_len = 0;

            // 当前帧丢弃，重新等待下一帧
            break;
        }
        // 写入缓冲区
        ble_buf[ble_buf_len++] = (char)data[i];
        // 检测结束符 ";;;"
        if(ble_buf_len >= BLE_FRAME_END_LEN &&memcmp(&ble_buf[ble_buf_len - BLE_FRAME_END_LEN],BLE_FRAME_END_STR,BLE_FRAME_END_LEN) == 0)
        {
            // 去掉结束符
            ble_buf_len -= BLE_FRAME_END_LEN;
            // 添加字符串结束符
            ble_buf[ble_buf_len] = '\0';

            //处理接收到的完整数据
            H_BLE_Data_Handle(ble_buf,ble_buf_len);
            // 清空缓冲区，准备下一帧
            memset(ble_buf, 0, sizeof(ble_buf));
            ble_buf_len = 0;
            break;
        }
    }
}


//------------------------BLE协议部分-----------------------

//单次发送最大16字节
#define BLE_SEND_ONCE_MAX_SIZE 16

// BLE 安全分包发送函数（自动切割长字符串，不乱码）
void H_BLE_Send_Str(char *str)
{
    if(str == NULL) return;
    int total_len = strlen(str);
    int pos = 0;
    // 循环分包发送
    while(pos < total_len)
    {
        int send_len = total_len - pos;
        if(send_len > BLE_SEND_ONCE_MAX_SIZE)
        {
            send_len = BLE_SEND_ONCE_MAX_SIZE;
        }
        // 临时缓冲区
        char temp_buf[BLE_SEND_ONCE_MAX_SIZE + 4] = {0}; // +4 留给 ;;;
        memcpy(temp_buf, str + pos, send_len);
        //最后一包追加结束符 ;;;
        if(pos + send_len >= total_len)
        {
            strcat(temp_buf, ";;;");
        }
        // 发送
        Send_Str(temp_buf);
        // 延时
        vTaskDelay(pdMS_TO_TICKS(15));
        // 偏移
        pos += send_len;
    }
}

//BLE发送
void Send_Str(char *str)
{
    if(str == NULL)
    {
        return;
    }
    if(tx_handle == 0)
    {
        ESP_LOGE(TAG,"TX Handle无效");
        return;
    }
    int rc = ble_gattc_write_no_rsp_flat(conn_handle,tx_handle,str,strlen(str));
    if(rc == 0)
    {
        //ESP_LOGI(TAG,"BLE TX: %s",str);
    }
    else
    {
        ESP_LOGE(TAG,"BLE发送失败 rc=%d",rc);
    }
}


/* ============================================================
 * Characteristic发现回调
 * ============================================================ */

static int chr_disc_cb(
    uint16_t conn_handle,
    const struct ble_gatt_error *error,
    const struct ble_gatt_chr *chr,
    void *arg)
{
    if(error->status != 0)
    {
        ESP_LOGI(TAG,
                 "Characteristic搜索完成");

        return 0;
    }

    if(chr->uuid.u.type != BLE_UUID_TYPE_16)
    {
        return 0;
    }

    uint16_t uuid = chr->uuid.u16.value;

    ESP_LOGI(TAG,
             "发现Characteristic UUID=0x%04X handle=%d",
             uuid,
             chr->val_handle);

    /* ========================================================
     * RX Notify
     * ======================================================== */

    if(uuid == BLE_RX_UUID)
    {
        rx_handle = chr->val_handle;

        /*
         * CCCD通常在 value_handle +1
         */

        rx_cccd_handle = chr->val_handle + 1;

        ESP_LOGI(TAG,
                 "找到RX Handle=%d CCCD=%d",
                 rx_handle,
                 rx_cccd_handle);

        /* 开启Notify */

        uint8_t notify_en[2] = {0x01, 0x00};

        int rc = ble_gattc_write_flat(
                     conn_handle,
                     rx_cccd_handle,
                     notify_en,
                     sizeof(notify_en),
                     NULL,
                     NULL);

        if(rc == 0)
        {
            ESP_LOGI(TAG,
                     "Notify开启成功 ✅");
        }
        else
        {
            ESP_LOGE(TAG,
                     "Notify开启失败 rc=%d",
                     rc);
        }
    }

    /* ========================================================
     * TX Write
     * ======================================================== */

    else if(uuid == BLE_TX_UUID)
    {
        tx_handle = chr->val_handle;

        ESP_LOGI(TAG,
                 "找到TX Handle=%d ✅",
                 tx_handle);
    }

    return 0;
}

/* ============================================================
 * Service发现回调
 * ============================================================ */

static int svc_disc_cb(
    uint16_t conn_handle,
    const struct ble_gatt_error *error,
    const struct ble_gatt_svc *service,
    void *arg)
{
    if(error->status != 0)
    {
        ESP_LOGI(TAG,
                 "Service搜索完成");

        return 0;
    }

    ESP_LOGI(TAG,
             "发现Service start=%d end=%d",
             service->start_handle,
             service->end_handle);

    /* 搜索Characteristic */

    ble_gattc_disc_all_chrs(
        conn_handle,
        service->start_handle,
        service->end_handle,
        chr_disc_cb,
        NULL);

    return 0;
}

/* ============================================================
 * 开始连接
 * ============================================================ */

static void ble_connect(
    const ble_addr_t *addr)
{
    ESP_LOGI(TAG,
             "开始连接设备...");

    int rc = ble_gap_connect(
                 own_addr_type,
                 addr,
                 30000,
                 NULL,
                 ble_gap_event,
                 NULL);

    if(rc != 0)
    {
        ESP_LOGE(TAG,
                 "连接失败 rc=%d",
                 rc);

        ble_start_scan();
    }
}

/* ============================================================
 * GAP事件
 * ============================================================ */

static int ble_gap_event(
    struct ble_gap_event *event,
    void *arg)
{
    switch(event->type)
    {
        /* ====================================================
         * 扫描结果
         * ==================================================== */

        case BLE_GAP_EVENT_DISC:

        {
            struct ble_hs_adv_fields fields;

            int rc = ble_hs_adv_parse_fields(
                        &fields,
                        event->disc.data,
                        event->disc.length_data);

            if(rc != 0)
            {
                return 0;
            }

            if(fields.name == NULL)
            {
                return 0;
            }

            char name[32] = {0};

            memcpy(name,
                   fields.name,
                   fields.name_len);

            name[fields.name_len] = 0;

            ESP_LOGI(TAG,
                     "发现设备: %s",
                     name);

            /* 找到目标 */

            if(strcmp(name, BLE_DEVICE_NAME) == 0)
            {
                ESP_LOGI(TAG,
                         "找到目标设备 ✅");

                /* 停止扫描 */

                ble_gap_disc_cancel();

                /* 保存地址 */

                memcpy(&peer_addr,
                       &event->disc.addr,
                       sizeof(ble_addr_t));

                /* 连接 */

                ble_connect(&peer_addr);
            }

            return 0;
        }

        /* ====================================================
         * 连接成功
         * ==================================================== */

        case BLE_GAP_EVENT_CONNECT:

            if(event->connect.status == 0)
            {
                ESP_LOGI(TAG,
                         "BLE连接成功 ✅");

                conn_handle =
                    event->connect.conn_handle;

                /* 搜索服务 */

                ble_gattc_disc_svc_by_uuid(
                    conn_handle,
                    (ble_uuid_t *)&service_uuid,
                    svc_disc_cb,
                    NULL);
            }
            else
            {
                ESP_LOGE(TAG,
                         "连接失败 status=%d",
                         event->connect.status);

                ble_start_scan();
            }

            return 0;

        /* ====================================================
         * Notify接收
         * ==================================================== */

        case BLE_GAP_EVENT_NOTIFY_RX:

            H_BLE_RECV_Handle(
                event->notify_rx.om->om_data,
                event->notify_rx.om->om_len);

            return 0;

        /* ====================================================
         * 断开连接
         * ==================================================== */

        case BLE_GAP_EVENT_DISCONNECT:

            ESP_LOGW(TAG,
                     "BLE断开连接");

            tx_handle = 0;
            rx_handle = 0;
            rx_cccd_handle = 0;

            /* 自动重连 */

            ble_start_scan();

            return 0;

        default:
            return 0;
    }
}

/* ============================================================
 * 开始扫描
 * ============================================================ */

static void ble_start_scan(void)
{
    struct ble_gap_disc_params scan_param;

    memset(&scan_param,
           0,
           sizeof(scan_param));

    scan_param.passive = 0;

    scan_param.itvl = 0x50;

    scan_param.window = 0x30;

    scan_param.filter_duplicates = 1;

    int rc = ble_gap_disc(
                 own_addr_type,
                 BLE_HS_FOREVER,
                 &scan_param,
                 ble_gap_event,
                 NULL);

    if(rc != 0)
    {
        ESP_LOGE(TAG,
                 "扫描启动失败 rc=%d",
                 rc);

        return;
    }

    ESP_LOGI(TAG,
             "开始扫描BLE设备...");
}

/* ============================================================
 * Host同步
 * ============================================================ */

static void ble_app_on_sync(void)
{
    int rc = ble_hs_id_infer_auto(
                 0,
                 &own_addr_type);

    if(rc != 0)
    {
        ESP_LOGE(TAG,
                 "地址生成失败 rc=%d",
                 rc);

        return;
    }

    ESP_LOGI(TAG,
             "BLE地址类型=%d",
             own_addr_type);

    ble_start_scan();
}

/* ============================================================
 * Host任务
 * ============================================================ */
static void ble_host_task(void *param)
{
    nimble_port_run();

    nimble_port_freertos_deinit();
}

//BLE初始化
void H_BLE_Init(void)
{
    /* 释放经典蓝牙 */
    esp_bt_controller_mem_release(
        ESP_BT_MODE_CLASSIC_BT);
    /* NimBLE */
    nimble_port_init();
    /* GAP/GATT */
    ble_svc_gap_init();
    ble_svc_gatt_init();
    /* 本机名称 */
    ble_svc_gap_device_name_set("ESP32_MASTER");
    /* Sync回调 */
    ble_hs_cfg.sync_cb =ble_app_on_sync;
    /* Host线程 */
    nimble_port_freertos_init(ble_host_task);
    ESP_LOGI(TAG,"BLE INIT OK");
}

