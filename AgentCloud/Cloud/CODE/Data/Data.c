#include "Data.h"
#include "BLE.h"
#include "HHTTPS.h"
#include "AI.h"

H_Data_Chat_T Data_Chat = {.is_IDLE=0,.CloudUploadPending=0,.UserMsg="",.AiRecv="",.dust="测量中",.temp="测量中",.humi="测量中",.fan="0"};


//提示词前缀
static const char PR[] =
    "你现在叫做小豆,是智能家居系统总控,需分析传感器给出建议并回复用户,尽量简洁作答,"
    "在你的回复中[FAN_SPEED]:\"0到3500RPM\"为控制风扇转速,"
    "[BROADCAST]:\"xxx\"为用户看到的消息,"
    "不允许在其它地方出现任何字符,特殊字符均采样英文字符,VOC范围0到1100正常";

//传感器消息前缀
static const char sensor_msg_pr[] = "[SENSOR_DATA]:";

//传感器消息组(前缀+后缀) 依次对应 dust/temp/humi/fan
static const char *snsor_msgs_group[][2] =
{
    {"VOC:",  "PPB"},
    {"室温:", "度"},
    {"湿度:", "%RH"},
    {"风扇:", "RPM"},
};

//用户消息前缀
static const char user_msg_pr[] = "[USER_MESSAGE]:";
//完整消息(提示词~300B+传感器~120B+用户消息600B, 1536足够)
static char full_msg[1536];

/**
 * @brief 拼接完整的AI提示词消息
 * @param user_msg 用户消息
 * @return 无
 */
void H_Data_ContectConv(char* user_msg)
{
    size_t len = 0;
    int n;
    memset(full_msg, 0, sizeof(full_msg));
    //提示词前缀
    n = snprintf(full_msg, sizeof(full_msg), "%s", PR);
    if(n < 0) return;
    len = (n < (int)sizeof(full_msg)) ? (size_t)n : sizeof(full_msg) - 1;
    //传感器数据块 [SENSOR_DATA]:"VOC:32PPM,室温:30度,湿度:55%RH,风扇:500RPM"
    n = snprintf(full_msg + len, sizeof(full_msg) - len,",%s\"%s%s%s,%s%s%s,%s%s%s,%s%s%s\"",sensor_msg_pr,snsor_msgs_group[0][0], Data_Chat.dust, snsor_msgs_group[0][1],snsor_msgs_group[1][0], Data_Chat.temp, snsor_msgs_group[1][1],snsor_msgs_group[2][0], Data_Chat.humi, snsor_msgs_group[2][1],snsor_msgs_group[3][0], Data_Chat.fan,   snsor_msgs_group[3][1]);
    if(n < 0) return;
    if((size_t)n >= sizeof(full_msg) - len)
    {
        return; //缓冲区已满
    }
    len += (size_t)n;
    //用户消息块 [USER_MESSAGE]:"xxx\r\n"
    snprintf(full_msg + len, sizeof(full_msg) - len, ",%s\"%s\"\r\n",user_msg_pr, (user_msg == NULL) ? "" : user_msg);

    // H_Debug("msg: %s\n", full_msg);

    //用户数据处理 + 转发AI
    //ASR完成识别后相当于用户消息了,不需要再重新发送
    //H_Data_Handle(UserData, full_msg,sizeof(full_msg));
    H_AI_Chat_Task(full_msg);


    
}


//////////////////////////////////////数据处理部分/////////////////////////////////////



/**
 * @brief 提取完整字段
 * @param dest     输出缓存
 * @param src      原始数据
 * @param key      查找key
 * @param max_len  输出缓存大小
 * @note 匹配到字段前缀后,将整个字段复制到输出缓存中
 * @return 1成功 0失败
 */
static uint8_t Extract_Full_Field(char *dest,const char *src,const char *key,uint16_t max_len)
{
    // 查找 key
    char *start = strstr(src, key);
    if(start == NULL)
    {
      return 0;
    }
    // 找字段结束（下一行 或 协议结束）
    char *end = strstr(start, "\r\n");
    // 如果没有换行
    if(end == NULL)
    {
      end = (char*)src + strlen(src);
    }
    uint16_t len = end - start;
    if(len >= max_len)
    {
      len = max_len - 1;
    }
    memset(dest, 0, max_len);
    memcpy(dest, start, len);
    dest[len] = '\0';
    return 1;
}




/**
 * @brief 原始数据处理
 * @note 用户数据主要用于截取
 * @note AI数据处理主要用于语音播报
 */
void H_Data_Handle(H_Data_Type_T type,char* data,uint16_t len)
{

  if(type == UserData)
  {
    //保存数据（补结束符，避免残留上一次的数据）
    uint16_t copy_len = (len >= sizeof(Data_Chat.UserMsg)) ? (sizeof(Data_Chat.UserMsg) - 1) : len;
    memcpy(Data_Chat.UserMsg,data,copy_len);
    Data_Chat.UserMsg[copy_len] = '\0';
    if(Extract_Full_Field(Data_Chat.UserMsg,data,"[USER_MESSAGE]",sizeof(Data_Chat.UserMsg)))
    {
      H_BLE_Send_Str(Data_Chat.UserMsg);
    }
  }
  else if(type == AiData)
  {
    //保存数据（补结束符，避免残留上一次的数据）
    uint16_t copy_len = (len >= sizeof(Data_Chat.AiRecv)) ? (sizeof(Data_Chat.AiRecv) - 1) : len;
    memcpy(Data_Chat.AiRecv,data,copy_len);
    Data_Chat.AiRecv[copy_len] = '\0';
    H_BLE_Send_Str(Data_Chat.AiRecv);
    //数据上报云平台
    //注意: 此处运行在AI的HTTP事件回调(esp_http_client内部任务)上下文中,
    //      不可直接调用H_HTTPS_Send_Cloud()发起第二个HTTPS连接,
    //      否则esp-tls资源冲突 + 回调任务栈不足, 必然 connect 超时。
    //      改为置位标志, 由独立任务 H_Cloud_Upload_Task() 在回调外完成上报。
    Data_Chat.CloudUploadPending = 1;
    //数据处理完成，进入空闲状态
    Data_Chat.is_IDLE=0;
  }
}