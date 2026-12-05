#include "HHTTPS.h"
#include "AI.h"
#include "Debug.h"
#include "BLE.h"
#include "esp_random.h"
#include "esp_heap_caps.h"
#include "lwip/dns.h"
#include "lwip/inet.h"
#include "esp_sntp.h"
#include <string.h>
#include <time.h>
#include <stdarg.h>

#include "Data.h"
#include "BLE.h"

extern H_Data_Chat_T Data_Chat;


// 嵌入的明道云服务器证书链(见 CMakeLists.txt 的 EMBED_TXTFILES)
extern const uint8_t mingdao_ca_pem_start[] asm("_binary_mingdao_ca_pem_start");
extern const uint8_t mingdao_ca_pem_end[]   asm("_binary_mingdao_ca_pem_end");


//---------------API配置------------------//
// API KEY
#define ARK_API_KEY "xxx"

// 推理模型ID 
// #define ENDPOINT_ID "xxx" // (2.0lite)
#define ENDPOINT_ID "xxx" // (2.0Pro)
// #define ENDPOINT_ID "xxx" // (DS_V4Pro)

// API地址
#define ARK_API_URL "https://ark.cn-beijing.volces.com/api/v3/chat/completions"

// 明道云 WebHook URL
#define MINGDAO_WEBHOOK_URL "xxx"


static const char *TAG = "HTTPS";


//---------------------------------------AI对话部分----------------------------------------//

//AI回复事件处理函数 事件回调(线程内部)
esp_err_t HTTP_event_handler(esp_http_client_event_t *evt)
{
    switch (evt->event_id)
    {
        case HTTP_EVENT_ERROR:
            ESP_LOGI(TAG, "HTTP_EVENT_ERROR");
            break;
        case HTTP_EVENT_ON_CONNECTED:
            ESP_LOGI(TAG, "HTTP_EVENT_ON_CONNECTED");
            break;
        case HTTP_EVENT_HEADER_SENT:
            ESP_LOGI(TAG, "HTTP_EVENT_HEADER_SENT");
            break;
        case HTTP_EVENT_ON_HEADER:
            ESP_LOGI(TAG,"HEADER=%s : %s",evt->header_key,evt->header_value);
            break;
        case HTTP_EVENT_ON_DATA:
            //printf("%.*s",evt->data_len,(char *)evt->data);
            //外部处理数据
            H_AI_Data_SM((char*)evt->data, (uint16_t)evt->data_len);
            break;
        case HTTP_EVENT_ON_FINISH:
            ESP_LOGI(TAG,"\nHTTP_EVENT_ON_FINISH");
            //切换状态机到数据处理状态
            AI_SM.statu = AI_Data_Handling; 
            //通知状态机处理数据
            H_AI_Data_SM(NULL,0);
            break;
        case HTTP_EVENT_DISCONNECTED:
            ESP_LOGI(TAG,"HTTP_EVENT_DISCONNECTED");
            break;
        default:
            break;
    }
    return ESP_OK;
}

/*
* @brief  HTTPS请求发送问题给AI
* @param  question 用户输入的问题字符串
* @return 无
*/
void H_HTTPS_Send_ChatRequest(char* question)
{
    //构建JSON
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root,"model",ENDPOINT_ID);
    cJSON *messages =cJSON_AddArrayToObject(root,"messages");
    cJSON *msg =cJSON_CreateObject();
    cJSON_AddStringToObject(msg,"role","user");
    cJSON_AddStringToObject(msg,"content",question);
    cJSON_AddItemToArray(messages,msg);


    //  关闭思考过程(节约Token,节约数据流开销)
    cJSON *thinking = cJSON_CreateObject();
    cJSON_AddStringToObject(thinking, "type", "disabled");
    cJSON_AddItemToObject(root, "thinking", thinking);


    // 生成紧凑JSON
    char *post_data =cJSON_PrintUnformatted(root);
    //ESP_LOGI(TAG,"POST JSON:");
    //ESP_LOGI(TAG,"%s",post_data);
    //HTTPS配置
    esp_http_client_config_t config = {
        .url = ARK_API_URL,
        .event_handler = HTTP_event_handler,
        .timeout_ms = 20000,
        .transport_type = HTTP_TRANSPORT_OVER_SSL,
        //导入ESP-IDF官方证书包
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t client =esp_http_client_init(&config);

    //设置POST请求
    esp_http_client_set_method(client,HTTP_METHOD_POST);

    // Content-Type
    esp_http_client_set_header(client,"Content-Type","application/json");

    // Authorization
    char auth[256];
    snprintf(auth,sizeof(auth),"Bearer %s",ARK_API_KEY);
    esp_http_client_set_header(client,"Authorization",auth);

    // POST BODY
    esp_http_client_set_post_field(client,post_data,strlen(post_data));

    //发送HTTPS请求
    //ESP_LOGI(TAG,"START HTTPS...");
    esp_err_t err =esp_http_client_perform(client);

    //请求结果
    if (err == ESP_OK)
    {
        // int status =esp_http_client_get_status_code(client);
        // int content_length =esp_http_client_get_content_length(client);
        //ESP_LOGI(TAG,"HTTP STATUS = %d",status);
        //ESP_LOGI(TAG,"CONTENT_LENGTH = %d",content_length);
        ESP_LOGE(TAG,"REQUEST OK");
    }
    else
    {
        //ESP_LOGE(TAG,"HTTPS FAIL: %s",esp_err_to_name(err));
        ESP_LOGE(TAG,"REQUEST Fail");
    }

    //清理
    esp_http_client_cleanup(client);
    cJSON_Delete(root);
    free(post_data);
    
}


//----------------------------------------------云平台部分----------------------------------------//

/*
* @brief  NTP同步时间: TLS证书校验依赖系统时间, 上电后必须先同步
* @param  timeout_ms 等待超时(ms); 0=默认15s
* @return true=时间有效(>=2025年), false=同步失败
*/
bool H_HTTPS_Sync_Time_Timeout(uint32_t timeout_ms)
{
    // 先查看当前时间(上电默认1970或编译时间)
    time_t now = time(NULL);
    struct tm ti;
    localtime_r(&now, &ti);
    ESP_LOGE(TAG, "time BEFORE sync: %04d-%02d-%02d %02d:%02d:%02d",
             ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
             ti.tm_hour, ti.tm_min, ti.tm_sec);

    // 已同步过则跳过(以2025-01-01为界, 避免RTC残留的过早时间导致证书校验失败)
    if(now >= 1735689600)
    {
        ESP_LOGE(TAG, "time already valid, skip sntp");
        return true;
    }

    if(timeout_ms == 0) timeout_ms = 15000;
    int max_retry = timeout_ms / 500;

    // 启动SNTP(国内NTP服务器)
    // 注意: 服务器个数受 CONFIG_LWIP_SNTP_MAX_SERVERS 限制, 超出部分被忽略
    esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "ntp.aliyun.com");     // 阿里云NTP(国内最稳)
    esp_sntp_setservername(1, "cn.pool.ntp.org");    // 备用1
    esp_sntp_setservername(2, "ntp.tencent.com");    // 备用2
    esp_sntp_init();

    // 等待同步
    int retry = 0;
    while(retry < max_retry)
    {
        vTaskDelay(500 / portTICK_PERIOD_MS);
        // 以SNTP状态为准, 比轮询系统时间更准确
        if(sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED)
        {
            time(&now);
            localtime_r(&now, &ti);
            ESP_LOGE(TAG, "SNTP synced: %04d-%02d-%02d %02d:%02d:%02d",
                     ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
                     ti.tm_hour, ti.tm_min, ti.tm_sec);
            return true;
        }
        retry++;
    }

    // 超时后兜底: 只要系统时间已变为有效, 也认为成功
    time(&now);
    localtime_r(&now, &ti);
    if(now >= 1735689600)
    {
        ESP_LOGE(TAG, "SNTP synced(late): %04d-%02d-%02d %02d:%02d:%02d",
                 ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
                 ti.tm_hour, ti.tm_min, ti.tm_sec);
        return true;
    }

    ESP_LOGE(TAG, "SNTP sync FAILED (timeout)");
    return false;
}

/*
* @brief  兼容入口: 默认等待15s的NTP同步
* @return true=时间有效, false=同步失败
*/
bool H_HTTPS_Sync_Time(void)
{
    return H_HTTPS_Sync_Time_Timeout(15000);
}

/*
* @brief  HTTPS请求发送数据给明道云平台
* @param  dust 烟雾传感器数据 
* @param  temp 温度传感器数据 
* @param  humi 湿度传感器数据 
* @param  fan 风扇转速数据 
* @param  user_msg 用户输入的消息数据
* @param  ai_reply AI回复的消息数据
* @return ESP_OK=上传成功, 其它=失败
*/
esp_err_t H_HTTPS_Send_Cloud(
    char* dust,
    char* temp,
    char* humi,
    char* fan,
    char* user_msg,
    char* ai_reply)
{

    /* 时间检查 */
    time_t now = time(NULL);

    struct tm t;
    localtime_r(&now, &t);

    // ESP_LOGI(TAG,
    //          "time = %04d-%02d-%02d %02d:%02d:%02d epoch=%ld",
    //          t.tm_year + 1900,
    //          t.tm_mon + 1,
    //          t.tm_mday,
    //          t.tm_hour,
    //          t.tm_min,
    //          t.tm_sec,
    //          (long)now);

    if(now < 1735689600)
    {
        ESP_LOGE(TAG, "SYSTEM TIME INVALID");

        if(!H_HTTPS_Sync_Time_Timeout(10000))
        {
            ESP_LOGE(TAG, "SNTP SYNC FAILED");
            return ESP_FAIL;
        }
    }

    /* 构建JSON */
    cJSON *root = cJSON_CreateObject();

    if(root == NULL)
    {
        ESP_LOGE(TAG, "JSON ROOT CREATE FAIL");
        return ESP_FAIL;
    }

    cJSON_AddStringToObject(root, "dust", dust);
    cJSON_AddStringToObject(root, "temperature", temp);
    cJSON_AddStringToObject(root, "humidity", humi);
    cJSON_AddStringToObject(root, "fan_speed", fan);
    cJSON_AddStringToObject(root, "user_msg", user_msg);
    cJSON_AddStringToObject(root, "ai_reply", ai_reply);

    char *post_data = cJSON_PrintUnformatted(root);

    if(post_data == NULL)
    {
        ESP_LOGE(TAG, "JSON PRINT FAIL");
        cJSON_Delete(root);
        return ESP_FAIL;
    }

    // ESP_LOGI(TAG, "POST LEN = %d", strlen(post_data));
    // ESP_LOGI(TAG, "POST DATA = %s", post_data);

    /* HTTPS配置 */
    esp_http_client_config_t config = {
        .url = MINGDAO_WEBHOOK_URL,
        .timeout_ms = 10000,
        .transport_type = HTTP_TRANSPORT_OVER_SSL,
        .cert_pem = (const char *)mingdao_ca_pem_start,
    };

    esp_http_client_handle_t client =
        esp_http_client_init(&config);

    if(client == NULL)
    {
        ESP_LOGE(TAG, "HTTP CLIENT INIT FAIL");

        free(post_data);
        cJSON_Delete(root);

        return ESP_FAIL;
    }

    esp_http_client_set_method(
        client,
        HTTP_METHOD_POST
    );

    esp_http_client_set_header(
        client,
        "Content-Type",
        "application/json"
    );

    esp_http_client_set_post_field(
        client,
        post_data,
        strlen(post_data)
    );

    // ESP_LOGI(TAG, "START HTTPS POST...");

    // 执行请求(最多重试3次)
    // 说明: 连接失败(ESP_ERR_HTTP_CONNECT)后 client 无法复用, 每次重试重建
    esp_err_t err   = ESP_FAIL;
    int       status = 0;
    const int max_attempt = 3;

    for(int attempt = 1; attempt <= max_attempt; attempt++)
    {
        if(attempt > 1)
        {
            // 重建 client
            esp_http_client_cleanup(client);
            client = esp_http_client_init(&config);
            if(client == NULL)
            {
                ESP_LOGE(TAG, "HTTP CLIENT REINIT FAIL");
                break;
            }
            esp_http_client_set_method(client, HTTP_METHOD_POST);
            esp_http_client_set_header(client, "Content-Type", "application/json");
            esp_http_client_set_post_field(client, post_data, strlen(post_data));
            // ESP_LOGE(TAG, "RETRY %d/%d ...", attempt, max_attempt);
        }

        err    = esp_http_client_perform(client);
        status = esp_http_client_get_status_code(client);

        // ESP_LOGI(TAG,
        //          "HTTP RESULT(attempt %d): err=%s(0x%x), status=%d",
        //          attempt,
        //          esp_err_to_name(err),
        //          err,
        //          status);

        if(err == ESP_OK)
        {
            break;
        }

        // 失败后短暂等待再重试(WiFi省电/瞬时抖动)
        if(attempt < max_attempt)
        {
            vTaskDelay(1500 / portTICK_PERIOD_MS);
        }
    }

    if(err != ESP_OK)
    {
        ESP_LOGE(TAG,
                 "HTTPS PERFORM FAIL: %s",
                 esp_err_to_name(err));
    }
    else if(status >= 200 && status < 300)
    {
        ESP_LOGI(TAG,
                 "MINGDAO UPLOAD SUCCESS");
    }
    else
    {
        ESP_LOGE(TAG,
                 "MINGDAO SERVER ERROR: HTTP %d",
                 status);
    }

    esp_http_client_cleanup(client);

    free(post_data);
    cJSON_Delete(root);

    // ESP_LOGI(TAG, "========== MINGDAO UPLOAD END ==========");

    return err;
}

/*
* @brief  云平台自检测试: 发送一段固定测试字符串给明道云
* @note   用于验证 HTTPS/TLS 证书链与系统时间是否正常
* @return ESP_OK=上传成功, 其它=失败
*/
esp_err_t H_CloudTest(void)
{
    ESP_LOGE(TAG, "===== CLOUD SELF TEST START =====");

    // 1. 确保NTP时间有效(TLS证书校验必需)
    if(!H_HTTPS_Sync_Time())
    {
        ESP_LOGE(TAG, "CLOUD TEST ABORT: SNTP sync failed");
        return ESP_FAIL;
    }

    // 2. 发送固定测试数据(字符串形式, 与正常上报字段一致)
    esp_err_t err = H_HTTPS_Send_Cloud(
        "TEST_DUST",
        "TEST_TEMP",
        "TEST_HUMI",
        "TEST_FAN",
        "[USER_MESSAGE]\"TEST_USER_MSG\"",
        "[!BROADCAST]\"TEST_AI_REPLY\""
    );

    if(err == ESP_OK)
    {
        ESP_LOGE(TAG, "===== CLOUD SELF TEST OK =====");
    }
    else
    {
        ESP_LOGE(TAG, "===== CLOUD SELF TEST FAIL =====");
    }
    return err;
}

/*
* @brief  云平台上报任务(独立上下文)
* @note   背景: H_HTTPS_Send_Cloud() 原先直接写在 AI 的 HTTP 事件回调
*         (HTTP_event_handler -> H_AI_Data_SM -> Result_Parse -> H_Data_Handle) 内,
*         而该回调运行在 esp_http_client 内部任务上下文:
*           1) 此时第一个 client 的 esp-tls/mbedTLS 资源尚未释放, 再建第二个连接会冲突
*           2) HTTP 回调任务栈远不足以完成 TLS 握手(需 ~10KB)
*         结果必然是 "Failed to open new connection in specified timeout"。
*         因此改为: 回调内只置位 Data_Chat.CloudUploadPending,
*         由本任务(独立栈, 独立优先级)在回调外执行上报。
* @param  arg 未使用
*/
void H_Cloud_Upload_Task(void *arg)
{
    (void)arg;
    while(1)
    {
        if(Data_Chat.CloudUploadPending)
        {
            Data_Chat.CloudUploadPending = 0;

            //等待AI那次HTTP会话彻底结束(client cleanup完成), 避免资源竞争
            vTaskDelay(pdMS_TO_TICKS(500));

            //上报前确保系统时间有效(TLS证书校验必需)
            //热复位时时间已有效会立即返回; 冷启动已同步过也会立即返回
            if(!H_HTTPS_Sync_Time())
            {
                ESP_LOGE(TAG, "CLOUD UPLOAD ABORT: time invalid");
                continue;
            }

            H_HTTPS_Send_Cloud(
                Data_Chat.dust,     // dust
                Data_Chat.temp,     // temp
                Data_Chat.humi,     // humi
                Data_Chat.fan,      // fan
                Data_Chat.UserMsg,  // user_msg
                Data_Chat.AiRecv    // ai_reply
            );
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

//===================豆包流式语音识别(ASR)===================//
// 旧版控制台凭据(语音技术控制台"服务接口认证信息")
// Secret Key 不用于WebSocket认证, 只需 APP ID + Access Token
#define ASR_APP_ID         "xxx"   // TODO: 你的APP ID
#define ASR_ACCESS_TOKEN   "xxx"   // TODO: 你的Access Token

// 资源ID: 实测正确值=1.0小时版(本机脚本已用Access Token验证:
// bigasr.duration返回101握手成功, seedasr.*均返回400不允许)
#define ASR_RESOURCE_ID "volc.bigasr.sauc.duration"

// 服务域名(WS握手的Host header必须用真实域名, 即使IP直连连接)
#define ASR_HOST_NAME "openspeech.bytedance.com"

// WebSocket端点(双向流式)
#define ASR_WS_URL "wss://openspeech.bytedance.com/api/v3/sauc/bigmodel"

// 直连IP列表: openspeech.bytedance.com 是多级CNAME链, lwip DNS解析失败
// 手动指定IP绕过DNS(以下IP在手机热点网络验证可达, CDN的IP可能变化需更新)
static const char *ASR_HOST_IPS[] = {
    "175.12.102.10",
    "175.6.29.4",
    "175.6.29.2",
    "175.12.102.11",
    "175.12.102.8",
    "175.6.29.6",
    "175.12.102.5",
    "175.12.102.6",
};

// 音频分片: 100ms = 16000Hz * 0.1s * 2字节 (100~200ms在豆包推荐范围,
// 小包配合TCP_SND_BUF=8KB可流水线缓冲2.5包, 兼顾内存和发送流畅)
#define ASR_AUDIO_CHUNK  3200

// 二进制帧协议: Header(4B) + Size(4B大端) + Payload
#define ASR_MSG_FULL_CLIENT  0x01   // 配置包(JSON)
#define ASR_MSG_AUDIO_ONLY   0x02   // 音频包
#define ASR_MSG_SERVER_RESP  0x09   // 服务器响应
#define ASR_MSG_ERROR        0x0F   // 错误消息

static esp_websocket_client_handle_t s_ws_client = NULL;
static volatile bool s_asr_connected = false;

// 认证headers(握手时使用, 须static持久)
static char s_asr_headers[512];

// 音频帧缓冲(4B头+4B序号+4B长度+150ms音频; 末包无序号用8B)
static uint8_t s_asr_frame[12 + ASR_AUDIO_CHUNK];

// 会话是否收到过识别文本(用于stop时打印总结)
static bool s_asr_got_text = false;

// 最新累计识别文本(结束时[OffA]打印服务器最终修正版, 341汉字够用)
static char s_asr_fulltext[1024];

// 上次收到的完整text(用于计算实时增量)
static char s_last_text[1024];

// 本轮用户对话临时缓存: 先写入临时变量, 再拷贝到 Data_Chat.UserMsg
// (不直接写 Data_Chat.UserMsg, 避免中途被上报任务读到半截内容)
static char s_user_msg_cache[1024];

// 接收分片累积缓冲(show_utterances=false后响应JSON<1KB, 2048够)
static uint8_t s_rx_buf[2048];

// 推流统计(调试用)
static uint32_t s_asr_send_bytes = 0;  // 已发送音频字节数
static uint32_t s_asr_send_pkts = 0;   // 已发送音频包数

// 音频序号: 配置包隐含seq=1, 首个音频包seq=2, 每包+1(实测确认)
static uint32_t s_asr_seq = 2;

// 识别结果BLE发送缓冲(格式化拼接后发给STM32)
static char s_ble_send[512];
// 格式化字符串写入dst(类似H_Debug的vsprintf, 但输出到buffer供BLE/串口发送)
// @param dst 目标buffer, dst_size buffer大小, fmt printf格式
// @return 实际写入字符数(不含结尾NUL), 超长自动截断防溢出
// 例: char msg[256]; H_ASR_Format(msg, sizeof(msg), "[OnA]:\"%s\"", text); H_BLE_Send_Str(msg);
int H_ASR_Format(char *dst, size_t dst_size, const char *fmt, ...)
{
    if(dst == NULL || dst_size == 0 || fmt == NULL) return 0;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(dst, dst_size, fmt, ap);
    va_end(ap);
    if(n < 0) return 0;
    if((size_t)n >= dst_size) n = (int)dst_size - 1;  // 超长截断
    return n;
}

// 生成随机UUID(8-4-4-4-12)
static void ASR_Gen_Uuid(char *buf)
{
    uint32_t r[4];
    for(int i = 0; i < 4; i++) r[i] = esp_random();
    sprintf(buf, "%08x-%04x-%04x-%04x-%04x%08x",
            (unsigned int)r[0],
            (unsigned int)((r[1] >> 16) & 0xFFFF),
            (unsigned int)(r[1] & 0xFFFF),
            (unsigned int)((r[2] >> 16) & 0xFFFF),
            (unsigned int)(r[2] & 0xFFFF),
            (unsigned int)r[3]);
}

// 构造4字节帧头(实测确认的位布局, 与服务器解析一致):
// h[0]: [3:0]=版本(1) [7:4]=头大小(1→4字节) => 0x11
// h[1]: [7:4]=消息类型 [3:0]=flags   (type高4位)
// h[2]: [7:4]=序列化   [3:0]=压缩    (serialization高4位)
// h[3]: 保留0
static void ASR_Build_Header(uint8_t h[4], uint8_t type, uint8_t flags, uint8_t serial, uint8_t comp)
{
    h[0] = 0x11;
    h[1] = (type << 4) | flags;
    h[2] = (serial << 4) | comp;
    h[3] = 0x00;
}

// 发送配置包(Full client request)
static esp_err_t ASR_Send_Config(void)
{
    // 构造配置JSON
    cJSON *root = cJSON_CreateObject();
    cJSON *user = cJSON_CreateObject();
    cJSON_AddStringToObject(user, "uid", "esp32c3");
    cJSON_AddItemToObject(root, "user", user);
    cJSON *audio = cJSON_CreateObject();
    cJSON_AddStringToObject(audio, "format", "pcm");
    cJSON_AddNumberToObject(audio, "rate", 16000);
    cJSON_AddNumberToObject(audio, "bits", 16);
    cJSON_AddNumberToObject(audio, "channel", 1);
    cJSON_AddItemToObject(root, "audio", audio);
    cJSON *request = cJSON_CreateObject();
    cJSON_AddStringToObject(request, "model_name", "bigmodel");
    cJSON_AddBoolToObject(request, "enable_punc", true);
    cJSON_AddBoolToObject(request, "enable_itn", true);
    cJSON_AddBoolToObject(request, "show_utterances", false);  // 不返回分句/分词详情, 减小响应JSON体积省内存
    cJSON_AddItemToObject(root, "request", request);

    char *json = cJSON_PrintUnformatted(root);
    int json_len = strlen(json);

    // 帧: 4B头 + 4B长度 + json(不压缩)
    uint8_t frame[8 + 512];
    ASR_Build_Header(frame, ASR_MSG_FULL_CLIENT, 0, 1, 0);  // JSON序列化, 无压缩
    frame[4] = (json_len >> 24) & 0xFF;
    frame[5] = (json_len >> 16) & 0xFF;
    frame[6] = (json_len >> 8) & 0xFF;
    frame[7] = json_len & 0xFF;
    memcpy(frame + 8, json, json_len);

    int ret = esp_websocket_client_send_bin(s_ws_client, (const char *)frame, 8 + json_len, pdMS_TO_TICKS(5000));

    cJSON_Delete(root);
    free(json);
    return (ret < 0) ? ESP_FAIL : ESP_OK;
}

// 发送一包音频(内部组帧)
// 正包(flags=1): Header + Seq(4B) + Size(4B) + 音频
// 末包(flags=2): Header + Size(4B=0), 不带序号(实测确认)
static esp_err_t ASR_Send_Audio_Packet(const uint8_t *pcm, size_t len, uint32_t seq, bool last)
{
    size_t frame_len;
    if(last)
    {
        ASR_Build_Header(s_asr_frame, ASR_MSG_AUDIO_ONLY, 2, 0, 0);
        s_asr_frame[4] = 0;
        s_asr_frame[5] = 0;
        s_asr_frame[6] = 0;
        s_asr_frame[7] = 0;
        frame_len = 8;
    }
    else
    {
        ASR_Build_Header(s_asr_frame, ASR_MSG_AUDIO_ONLY, 1, 0, 0);
        s_asr_frame[4] = (seq >> 24) & 0xFF;
        s_asr_frame[5] = (seq >> 16) & 0xFF;
        s_asr_frame[6] = (seq >> 8) & 0xFF;
        s_asr_frame[7] = seq & 0xFF;
        s_asr_frame[8] = (len >> 24) & 0xFF;
        s_asr_frame[9] = (len >> 16) & 0xFF;
        s_asr_frame[10] = (len >> 8) & 0xFF;
        s_asr_frame[11] = len & 0xFF;
        if(len > 0) memcpy(s_asr_frame + 12, pcm, len);
        frame_len = 12 + len;
    }

    int ret = esp_websocket_client_send_bin(s_ws_client, (const char *)s_asr_frame, frame_len, pdMS_TO_TICKS(500));  // 500ms超时防主循环长时间卡死
    if(ret > 0)
    {
        s_asr_send_bytes += len;  // 统计音频字节(不含帧头)
        s_asr_send_pkts++;
    }
    return (ret < 0) ? ESP_FAIL : ESP_OK;
}

// 解析服务器响应(single增量模式: result.text为新识别出的字, 直接打印即可无重复)
// data指向static s_rx_buf(可写), 直接在缓冲内设NUL解析, 避免大栈数组截断长句
static void ASR_Parse_Response(uint8_t *data, int len)
{
    if(len < 12) return;

    uint8_t type = data[1] >> 4;   // type在高4位(与发送布局一致)

    if(type == ASR_MSG_ERROR)
    {
        // 错误帧: 头(4B) + 错误码(4B) + 错误信息大小(4B) + 错误信息
        uint32_t code = ((uint32_t)data[4] << 24) | (data[5] << 16) | (data[6] << 8) | data[7];
        H_Debug("[ASR] error code=%lu\n", (unsigned long)code);
        return;
    }

    if(type != ASR_MSG_SERVER_RESP) return;

    // 响应帧: 头(4B) + 序号(4B) + 大小(4B) + JSON
    uint32_t plen = ((uint32_t)data[8] << 24) | (data[9] << 16) | (data[10] << 8) | data[11];
    if(plen > (uint32_t)(len - 12)) plen = (uint32_t)(len - 12);
    if(12 + plen >= sizeof(s_rx_buf)) return;   // 越界保护
    data[12 + plen] = '\0';                     // 设NUL结尾

    cJSON *root = cJSON_Parse((const char *)(data + 12));
    if(root == NULL) return;
    cJSON *result = cJSON_GetObjectItem(root, "result");
    cJSON *text = (result) ? cJSON_GetObjectItem(result, "text") : NULL;

    // 实时输出服务器每包text的增量, 前缀[OnA]; 结束时[OffA]打印完整修正版
    if(cJSON_IsString(text) && text->valuestring[0] != '\0')
    {
        const char *t = text->valuestring;
        size_t last_len = strlen(s_last_text);
        size_t tlen = strlen(t);

        // 完整保存(供[OffA]结束输出)
        strncpy(s_asr_fulltext, t, sizeof(s_asr_fulltext) - 1);
        s_asr_fulltext[sizeof(s_asr_fulltext) - 1] = '\0';
        s_asr_got_text = true;

        // 实时增量打印
        if(tlen == last_len && strcmp(t, s_last_text) == 0)
        {
            // 与上次相同: 无新内容, 跳过
        }
        else if(tlen > last_len && strncmp(t, s_last_text, last_len) == 0)
        {
            // 前缀扩展(正常追加): 实时输出新增识别文字(不重复)
            // H_Debug("[OnA]:\"%s\"\n", t + last_len);
            // 拼接后发送至stm32
            H_ASR_Format(s_ble_send, sizeof(s_ble_send), "[OnA]:\"%s\"", t + last_len);
            H_BLE_Send_Str(s_ble_send);
        }
        else if(tlen > last_len)
        {
            // text被服务器修正(非纯前缀): 找last在t中的位置打其后新增; 找不到则不打(防重复)
            char *p = strstr(t, s_last_text);
            if(p && tlen > (size_t)(p - t) + last_len)
            {
                // H_Debug("[OnA]:\"%s\"\n", t + (p - t) + last_len);
                // 拼接后发送至stm32
                H_ASR_Format(s_ble_send, sizeof(s_ble_send), "[OnA]:\"%s\"", t + (p - t) + last_len);
                H_BLE_Send_Str(s_ble_send);
            }
        }
        // t比last短(服务器回退修正中): 本轮不打印, 等重新增长

        // 始终跟踪服务器最新完整text
        strncpy(s_last_text, t, sizeof(s_last_text) - 1);
        s_last_text[sizeof(s_last_text) - 1] = '\0';
    }
    cJSON_Delete(root);
}

// WebSocket事件回调(内部任务上下文)
static void ASR_Event_Handler(void *args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    //esp_websocket_event_data_t *data = (esp_websocket_event_data_t *)event_data;
    switch(event_id)
    {
        case WEBSOCKET_EVENT_CONNECTED:
            s_asr_connected = true;
            // H_Debug("[ASR] WSconnected\n");
            break;
        case WEBSOCKET_EVENT_DISCONNECTED:
            s_asr_connected = false;
            H_Debug("[ASR] WSdisconnected\n");
            break;
        case WEBSOCKET_EVENT_DATA:
        {
            // 分片累积: 大响应被拆成多次DATA事件, 按payload_offset拼接
            esp_websocket_event_data_t *d = (esp_websocket_event_data_t *)event_data;
            if(d->payload_offset + d->data_len <= (int)sizeof(s_rx_buf))
            {
                memcpy(s_rx_buf + d->payload_offset, d->data_ptr, d->data_len);
                if(d->payload_offset + d->data_len >= d->payload_len)
                {
                    ASR_Parse_Response(s_rx_buf, d->payload_len);
                }
            }
            break;
        }
        case WEBSOCKET_EVENT_ERROR:
        {
            esp_websocket_event_data_t *d =(esp_websocket_event_data_t *)event_data;

            H_Debug("[ASR] ERROR\n");
            H_Debug("[ASR] ERROR heap=%lu\n",(unsigned long)esp_get_free_heap_size());
            H_Debug("  error_type=%d\n",
                    d->error_handle.error_type);

            H_Debug("  tls_esp_err=%d (0x%08X) [%s]\n",
                    d->error_handle.esp_tls_last_esp_err,
                    (unsigned int)d->error_handle.esp_tls_last_esp_err,
                    esp_err_to_name(d->error_handle.esp_tls_last_esp_err));

            H_Debug("  tls_stack_err=%d (0x%08X)\n",
                    d->error_handle.esp_tls_stack_err,
                    (unsigned int)d->error_handle.esp_tls_stack_err);

            H_Debug("  cert_flags=0x%08X\n",
                    (unsigned int)d->error_handle.esp_tls_cert_verify_flags);

            H_Debug("  ws_handshake=%d\n",
                    d->error_handle.esp_ws_handshake_status_code);

            H_Debug("  sock_errno=%d\n",
                    d->error_handle.esp_transport_sock_errno);

            break;
        }
        default:
            break;
    }
}

// 启动ASR会话: 建连 + 发配置包
void H_ASR_Start(void)
{
    if(s_ws_client != NULL) return;  // 已在会话

    // 注册本地DNS映射: 域名->IP(绕过多级CNAME外部DNS解析失败)
    // 使esp_websocket_client能用域名host, SNI/Host/证书校验全部正常
    ip_addr_t dns_ip = {0};
    dns_ip.type = IPADDR_TYPE_V4;
    dns_ip.u_addr.ip4.addr = ipaddr_addr(ASR_HOST_IPS[0]);
    if(dns_local_addhost(ASR_HOST_NAME, &dns_ip) == ERR_OK)
    {
        // H_Debug("[ASR] dns: %s -> %s\n", ASR_HOST_NAME, ASR_HOST_IPS[0]);
    }

    // 生成请求ID + 认证headers(旧版控制台格式: APP ID + Access Token)
    // Host由transport_ws按host自动生成(现host=域名, 无需自定义Host)
    char req_id[40];
    ASR_Gen_Uuid(req_id);
    snprintf(s_asr_headers, sizeof(s_asr_headers),
             "X-Api-App-Key: %s\r\n"
             "X-Api-Access-Key: %s\r\n"
             "X-Api-Resource-Id: %s\r\n"
             "X-Api-Request-Id: %s\r\n"
             "X-Api-Sequence: -1\r\n",
             ASR_APP_ID, ASR_ACCESS_TOKEN, ASR_RESOURCE_ID, req_id);

    // H_Debug("[ASR] free heap=%lu\n", (unsigned long)esp_get_free_heap_size());

    // 域名直连(本地DNS映射到IP), 等待最多8秒
    esp_websocket_client_config_t cfg = {
        .uri = ASR_WS_URL,          // host=域名(本地DNS解析到IP)
        .headers = s_asr_headers,
        .buffer_size = 1024,        // 接收缓冲(响应分片由s_rx_buf累积)
        .transport = WEBSOCKET_TRANSPORT_OVER_SSL,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .disable_auto_reconnect = true,
        .task_stack = 4096,
        .network_timeout_ms = 10000,
    };
    s_ws_client = esp_websocket_client_init(&cfg);
    if(s_ws_client == NULL)
    {
        H_Debug("[ASR] init fail heap=%lu\n", (unsigned long)esp_get_free_heap_size());
        return;
    }
    esp_websocket_register_events(s_ws_client, WEBSOCKET_EVENT_ANY, ASR_Event_Handler, NULL);

    if(esp_websocket_client_start(s_ws_client) != ESP_OK)
    {
        H_Debug("[ASR] start fail\n");
        esp_websocket_client_destroy(s_ws_client);
        s_ws_client = NULL;
        return;
    }

    // 等待连接成功(最多8秒, 网络慢时TLS握手需数秒)
    uint32_t wait = 0;
    while(!s_asr_connected && wait < 8000)
    {
        vTaskDelay(50 / portTICK_PERIOD_MS);
        wait += 50;
    }

    if(!s_asr_connected)
    {
        H_Debug("[ASR] connect timeout (%s)\n", ASR_HOST_NAME);
        esp_websocket_client_stop(s_ws_client);
        esp_websocket_client_destroy(s_ws_client);
        s_ws_client = NULL;
        s_asr_connected = false;
        return;
    }

    //H_Debug("[ASR] connected via %s\n", ASR_HOST_NAME);

    // 发送配置包(失败则关闭连接, 避免无配置空推)
    if(ASR_Send_Config() != ESP_OK)
    {
        H_Debug("[ASR] send config fail\n");
        esp_websocket_client_stop(s_ws_client);
        esp_websocket_client_destroy(s_ws_client);
        s_ws_client = NULL;
        s_asr_connected = false;
        return;
    }
    s_asr_got_text = false;
    s_asr_fulltext[0] = '\0';
    s_last_text[0] = '\0';
    s_asr_send_bytes = 0;
    s_asr_send_pkts = 0;
    s_asr_seq = 2;   // 配置包隐含seq=1, 音频从2开始
    // H_Debug("[ASR] start ok\n");
    //通知stm32识别开始了
    H_BLE_Send_Str("[AsrSta]:\"2.2\"");
}

// 查询ASR会话是否已连接(供上层判断是否可推流)
bool H_ASR_IsConnected(void)
{
    return (s_ws_client != NULL && s_asr_connected);
}

// 推送一段音频(自动按100ms拆包, seq递增)
void H_ASR_Send_Audio(const uint8_t *pcm, size_t len)
{
    if(s_ws_client == NULL || !s_asr_connected || pcm == NULL) return;

    for(size_t off = 0; off < len; off += ASR_AUDIO_CHUNK)
    {
        size_t n = (len - off > ASR_AUDIO_CHUNK) ? ASR_AUDIO_CHUNK : (len - off);
        ASR_Send_Audio_Packet(pcm + off, n, s_asr_seq++, false);
    }
}

// 结束ASR会话: 发末包 + 关闭连接
void H_ASR_Stop(void)
{
    if(s_ws_client == NULL) return;

    // 发末包(空音频, flags=负包, 通知服务器音频结束)
    ASR_Send_Audio_Packet(NULL, 0, s_asr_seq, true);

    // 等待服务器返回最终识别结果(末包后输出修正后的完整文本)
    vTaskDelay(800 / portTICK_PERIOD_MS);

    // 打印最终修正总结(完整一句)
    if(s_asr_got_text)
    {
        // H_Debug("[OffA]:\"%s\"\n", s_asr_fulltext);
        // 先把识别结果写入临时缓存(不直接改 Data_Chat.UserMsg)
        strncpy(s_user_msg_cache, s_asr_fulltext, sizeof(s_user_msg_cache) - 1);
        s_user_msg_cache[sizeof(s_user_msg_cache) - 1] = '\0';

        // 基于临时缓存拼接协议帧发送到stm32
        H_ASR_Format(s_ble_send, sizeof(s_ble_send), "[OffA]:\"%s\"", s_user_msg_cache);
        H_BLE_Send_Str(s_ble_send);

        // 临时缓存内容拷入 Data_Chat.UserMsg, 供云平台上报使用
        strncpy(Data_Chat.UserMsg, s_user_msg_cache, sizeof(Data_Chat.UserMsg) - 1);
        Data_Chat.UserMsg[sizeof(Data_Chat.UserMsg) - 1] = '\0';

        H_Data_ContectConv(s_user_msg_cache);
        s_asr_got_text = false;
    }
    // H_Debug("[ASR] stop\n");

    esp_websocket_client_close(s_ws_client, pdMS_TO_TICKS(3000));
    esp_websocket_client_destroy(s_ws_client);
    s_ws_client = NULL;
    s_asr_connected = false;
    s_asr_fulltext[0] = '\0';
    // //临时诊断*** 看本轮ASR会话后heap是否恢复(对比start前)
    // H_Debug("[ASR] stop heap=%lu\n", (unsigned long)esp_get_free_heap_size());
    // //***
}


