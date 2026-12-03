#include "iap.h"
#include "RingBuf.h"
#include "boot.h"
#include "main.h"
#include "usart.h"
#include "lcd.h"
#include <string.h>
#include <stdio.h>

#define RING_SZ 2048
#define STATUS_SUCCESS 0
#define STATUS_CHUNKERR 1
#define STATUS_SEQERR 2
#define STATUS_LENERR 3
#define STATUS_PROGRAMERR 4
#define STATUS_CRCERR 5
#define STATUS_FRAMETYPEERR 6
#define STATUS_ERASEERR 7
#define STATUS_TIMEOUT 8
#define STATUS_IMGCRCERR 9   /* END 帧收到了，但设备算出的整包 CRC32 与 BEGIN 声明的不一致 */

/* 空闲超时：多久收不到任何字节就判定上位机放弃、退出 IAP 回到失败界面。
 * 这个值必须明显大于上位机"重试次数 × 单帧超时"的最坏窗口（默认 8 × 1.5s = 12s），
 * 否则上位机还在重传，设备已经退出循环，剩下的重传全会打到空处 —— 原来的 10s 就是这样翻车的。 */
#define IAP_IDLE_TIMEOUT_MS 30000
/* 空缓冲时的轮询粒度。原来 100ms 会让每帧的往返最差多等 100ms，
 * BLE 下实测只有 1.8KB/s；降到 10ms 后响应快得多，吞吐跟着上来，整体暴露时间更短。 */
#define IAP_IDLE_TICK_MS    10
static volatile uint8_t ring[RING_SZ];
Ring_BufferTypeDef_t ring_buf_dec;
static uint8_t rx_byte;

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != USART1) return;
    Ring_Buffer_WriteByte(&ring_buf_dec, &rx_byte);
    HAL_UART_Receive_IT(huart, &rx_byte, 1);
}


/* ---------- CRC ---------- */
static uint16_t crc16(const uint8_t *p, uint32_t n)
{
    uint16_t c = 0xFFFFU;
    while (n--) {
        c ^= (uint16_t)(*p++) << 8;
        for (int k = 0; k < 8; k++)
            c = (c & 0x8000U) ? (uint16_t)((c << 1) ^ 0x1021U) : (uint16_t)(c << 1);
    }
    return c;
}

uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFU;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xEDB88320U & (0U - (c & 1U)));
    }
    return ~c;
}

/* ---------- TX ---------- */
static void tx(const uint8_t *p, uint32_t n)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)p, (uint16_t)n, HAL_MAX_DELAY);
}

/* ACK 帧：payload = status u16 [+ 8 字节附加证据]
   附加证据只在 END 整包校验失败（STATUS_IMGCRCERR）时携带：
   got u32（设备实际写进 Flash 的字节数）| crc32 u32（设备自己算出的整包 CRC） */
static void send_ack_raw(uint16_t seq, uint16_t status, const uint8_t *extra, uint16_t extra_len)
{
    uint8_t frame[9 + 2 + 8];           /* 9 = 同步2+类型1+序号2+长度2+CRC2；payload = status2 + 证据8 */
    uint16_t pl = (uint16_t)(2 + extra_len);
    frame[0] = 0xAA; frame[1] = 0x55;
    frame[2] = IAP_TYPE_ACK;
    frame[3] = (uint8_t)(seq & 0xFF); frame[4] = (uint8_t)(seq >> 8);//小端模式
    frame[5] = (uint8_t)(pl & 0xFF); frame[6] = (uint8_t)(pl >> 8);//长度
    frame[7] = (uint8_t)(status & 0xFF); frame[8] = (uint8_t)(status >> 8);//payload 状态
    if (extra_len) memcpy(&frame[9], extra, extra_len);
    uint16_t c = crc16(&frame[2], 5 + pl);//计算crc16（type..payload）
    frame[7 + pl] = (uint8_t)(c & 0xFF);//CRC低8位
    frame[8 + pl] = (uint8_t)(c >> 8);
    tx(frame, 9 + pl);
}

static void send_ack(uint16_t seq, uint16_t status)
{
    send_ack_raw(seq, status, NULL, 0);
}

/* ---------- Flash ---------- */
static uint8_t erase_app(void)
{
    FLASH_EraseInitTypeDef e = {0};
    uint32_t err;
    e.TypeErase = FLASH_TYPEERASE_SECTORS;
    e.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    e.NbSectors = 1;
    for (uint32_t s = FLASH_SECTOR_3; s <= FLASH_SECTOR_7; s++) 
    {
        e.Sector = s;
        if (HAL_FLASHEx_Erase(&e, &err) != HAL_OK) 
        {
            return STATUS_ERASEERR;
        }
    }
    return STATUS_SUCCESS;
}

static uint8_t meta_update(uint32_t total, uint32_t crc)
{
    FLASH_EraseInitTypeDef e = {0};
    uint32_t err;
    e.TypeErase = FLASH_TYPEERASE_SECTORS;
    e.Sector = FLASH_SECTOR_2;
    e.NbSectors = 1;
    e.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    if (HAL_FLASHEx_Erase(&e, &err) != HAL_OK) return STATUS_ERASEERR;
    uint32_t m[5] = { BOOT_MAGIC, 0, total, crc, 0 };
    for (int i = 0; i < 5; i++)
    {
        if(HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, META_ADDR + 4 * i, m[i]) != HAL_OK)
        {
            return STATUS_PROGRAMERR;
        }
    }
    return STATUS_SUCCESS;
}
/* ---------- parser ---------- */
enum { S_SYNC1, S_SYNC2, S_HDR, S_PAYLOAD, S_CRC };
static uint8_t  state;
static uint8_t  hdr[5];                 /* type, seq lo, seq hi, len lo, len hi */
static uint8_t  payload[IAP_MAX_CHUNK];
static uint16_t plen, pidx;
static uint8_t  crcb[2];

static uint32_t total_len, image_crc, cursor, got;
static uint16_t expect_seq, chunk;
static uint8_t  started;

/* 串口接收错误回调 —— 原来工程里没有这个函数，属于隐性致命缺陷。
 *
 * 机理：本工程用 HAL_UART_Receive_IT 单字节接收，靠 RxCpltCallback 自己 re-arm。
 * 一旦 UART 报 ORE（溢出，最常见）/ FE / NE / PE，HAL 的 UART_IRQHandler 会置 ErrorCode、
 * 把 RxState 打回 READY、调用 ErrorCallback，但 **不会** 重新挂 Receive_IT。
 * 结果：IAP_Run 这个 for(;;) 还活得好好的（超时照常累加、30s 后正常退出并显示 Firmware Error），
 * 但 UART 接收中断已经永久停了，一个字节都收不到，只能复位才恢复。
 * 现场表现：传到某处之后，所有帧（包括 9 字节的探测帧）全部无应答，屏幕却一直停在 IAP receiving。
 *
 * 这里把四个错误标志清干净、把 RxState 复位、重新挂上接收，并把帧解析位置回退到找同步头，
 * 避免半截帧残留在解析状态里。注意不能动 started/expect_seq —— 升级会话本身要继续。
 */
volatile uint16_t uart_err_cnt = 0;
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != USART1) return;
    __HAL_UART_CLEAR_OREFLAG(huart);
    __HAL_UART_CLEAR_NEFLAG(huart);
    __HAL_UART_CLEAR_FEFLAG(huart);
    __HAL_UART_CLEAR_PEFLAG(huart);
    huart->ErrorCode = HAL_UART_ERROR_NONE;
    huart->RxState = HAL_UART_STATE_READY;
    state = S_SYNC1;
    uart_err_cnt++;
    HAL_UART_Receive_IT(huart, &rx_byte, 1);
}

static void handle_frame(void)//帧处理
{
    uint8_t type = hdr[0];
    uint16_t seq = (uint16_t)(hdr[1] | (hdr[2] << 8));
    uint16_t len = (uint16_t)(hdr[3] | (hdr[4] << 8));

    /* 序号语义：ACK 里的 seq 永远回报"设备下一次想要的帧号" expect_seq。
       上位机每收到一条 ACK，就把这条 ACK 的 seq 当作下一帧的 seq 发出去，
       自己不再维护序号，也就不会出现"上位机以为写成功、其实没写"的情况。 */

    if (type == IAP_TYPE_BEGIN && len == 10) //起始帧处理
    {
        total_len = (uint32_t)(payload[0] | (payload[1] << 8) | (payload[2] << 16) | (payload[3] << 24));
        image_crc = (uint32_t)(payload[4] | (payload[5] << 8) | (payload[6] << 16) | (payload[7] << 24));
        chunk     = (uint16_t)(payload[8] | (payload[9] << 8));
        if (chunk == 0 || chunk > IAP_MAX_CHUNK || total_len == 0 || total_len > (0x74000U)) 
        {
            send_ack(expect_seq, STATUS_CHUNKERR); return;
        }
        HAL_FLASH_Unlock();//chunk正确，解锁flash
        if(erase_app() == STATUS_ERASEERR)//擦除应用区
        {
            send_ack(expect_seq, STATUS_ERASEERR); 
            return;
        }
        cursor = APP_ADDR; got = 0; expect_seq = 0; started = 1;
        LCD_Fill(0, 0, LCD_X_MAX, LCD_Y_MAX, BLACK);  // 清屏
        LCD_ShowString((LCD_W_pixel - (sizeof("IAP receiving") - 1) * 8) / 2,
                       (LCD_H_pixel - 16) / 2,
                       (uint8_t *)"IAP receiving", WHITE, BLACK, LCD_FONT_8X16, 0);
        send_ack(expect_seq, STATUS_SUCCESS);   /* seq=0：擦除完成，请从第 0 帧开始 */
    } 
    else if (type == IAP_TYPE_DATA && started) //数据帧处理
    {
        if (seq != expect_seq) 
        {
            /* 序号对不上：直接告诉上位机我真正要哪一帧 */
            send_ack(expect_seq, STATUS_SEQERR); return; 
        }
        if (len == 0 || (len & 3U) || got + len > total_len) { send_ack(expect_seq, STATUS_LENERR); return; }
        uint32_t block_start = cursor;          /* 整块重传时从块首重新写，避免半块错位 */
        for (uint16_t i = 0; i < len; i += 4) 
        {
            uint32_t w = (uint32_t)(payload[i] | (payload[i+1] << 8) | (payload[i+2] << 16) | (payload[i+3] << 24));
            if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, block_start + i, w) != HAL_OK) 
            {
                send_ack(expect_seq, STATUS_PROGRAMERR); return;
            }
            /* 地址由 block_start + i 决定，cursor 在整块写完后统一推进 */
        }
        cursor = block_start + len;
        got += len; expect_seq++;
        send_ack(expect_seq, STATUS_SUCCESS);   /* 第 seq 帧已收下，下一次要 expect_seq */
    } 
    else if (type == IAP_TYPE_END && started) //结束帧处理
    {
        if (seq != expect_seq)                  /* 还有块没写完，回 SEQERR 让上位机补发 */
        {
            send_ack(expect_seq, STATUS_SEQERR); return;
        }
        uint32_t c = crc32((const uint8_t *)APP_ADDR, total_len);
        if (c == image_crc) 
        {
            uint8_t ret = meta_update(total_len, image_crc);
            if(ret != STATUS_SUCCESS)//更新元数据
            {
                send_ack(expect_seq, ret); 
                return;
            }
            HAL_FLASH_Lock();
            send_ack(expect_seq, STATUS_SUCCESS);
            LCD_Fill(0, 0, LCD_X_MAX, LCD_Y_MAX, BLACK);  // 清屏
            LCD_ShowString((LCD_W_pixel - (sizeof("IAP SUCCESS, booting") - 1) * 8) / 2,
                           (LCD_H_pixel - 16) / 2,
                           (uint8_t *)"IAP SUCCESS, booting", WHITE, BLACK, LCD_FONT_8X16, 0);
            Boot_JumpToApp();
        } 
        else 
        {
            uint8_t extra[8];   /* 带上证据，让上位机分清是"少写块"还是"内容写错" */
            extra[0] = (uint8_t)(got & 0xFF);   extra[1] = (uint8_t)(got >> 8);
            extra[2] = (uint8_t)(got >> 16);    extra[3] = (uint8_t)(got >> 24);
            extra[4] = (uint8_t)(c & 0xFF);     extra[5] = (uint8_t)(c >> 8);
            extra[6] = (uint8_t)(c >> 16);      extra[7] = (uint8_t)(c >> 24);
            send_ack_raw(expect_seq, STATUS_IMGCRCERR, extra, 8);
        }
    } 
    else //其他帧类型处理
    {
        send_ack(expect_seq, STATUS_FRAMETYPEERR);
    }
}

void IAP_Run(void)//帧接收状态机，接收到CRC后进入帧处理完成一帧的接收和处理
{
    uint16_t timeout = 0;
    state = S_SYNC1; started = 0;
    Ring_Buffer_Init(&ring_buf_dec, ring, RING_SZ);//初始化环形缓冲区
    HAL_UART_Receive_IT(&huart1, &rx_byte, 1);//开启中断接收
    LCD_Fill(0, 0, LCD_X_MAX, LCD_Y_MAX, BLACK);  // 清屏
    LCD_ShowString((LCD_W_pixel - (sizeof("IAP wait begin") - 1) * 8) / 2,
                   (LCD_H_pixel - 16) / 2,
                   (uint8_t *)"IAP wait begin", WHITE, BLACK, LCD_FONT_8X16, 0);

    for (;;) 
    {
        uint8_t b;
        if (Ring_Buffer_Read(&ring_buf_dec, &b, 1) != 0) /* 0=取到数据；-1=缓冲里不够一个字节 */
        {
            HAL_Delay(IAP_IDLE_TICK_MS);
            timeout += IAP_IDLE_TICK_MS;
            if(timeout > IAP_IDLE_TIMEOUT_MS)
            {
                send_ack(UINT16_MAX, STATUS_TIMEOUT);
                HAL_FLASH_Lock();
                HAL_UART_AbortReceive(&huart1);
                state = S_SYNC1; started = 0;
                return;
            }
            /* 空闲时才刷新串口错误计数：联调时一眼就能看出“变聋”是不是吃到了 ORE/FE/NE/PE。
               放在空闲分支里，不会干扰正在接收的帧。 */
            {
                static uint16_t err_shown = 0;
                if (uart_err_cnt != err_shown && timeout > 200)
                {
                    char m[24];
                    err_shown = uart_err_cnt;
                    sprintf(m, "uart err %u", (unsigned)uart_err_cnt);
                    LCD_ShowString(8, 8, (uint8_t *)m, RED, BLACK, LCD_FONT_8X16, 0);
                }
            }
            continue;
        }
        timeout = 0;
        switch (state) {
        case S_SYNC1: if (b == 0xAA) state = S_SYNC2; break;
        case S_SYNC2: state = (b == 0x55) ? S_HDR : S_SYNC1; pidx = 0; break;
        case S_HDR:
            hdr[pidx++] = b;//缓存帧头(type, seq lo, seq hi, len lo, len hi)
            if (pidx == 5) {
                plen = (uint16_t)(hdr[3] | (hdr[4] << 8));
                if (plen > IAP_MAX_CHUNK) { state = S_SYNC1; } //超出块大小
                else { pidx = 0; state = plen ? S_PAYLOAD : S_CRC; }
            }
            break;
        case S_PAYLOAD:
            payload[pidx++] = b;
            if (pidx == plen) { pidx = 0; state = S_CRC; }
            break;
        case S_CRC:
            crcb[pidx++] = b;
            if (pidx == 2) {
                uint16_t rx = (uint16_t)(crcb[0] | (crcb[1] << 8));
                uint8_t buf[5 + IAP_MAX_CHUNK];
                memcpy(buf, hdr, 5);
                memcpy(buf + 5, payload, plen);
                if (crc16(buf, 5 + plen) == rx) handle_frame();//CRC校验通过进入处理
                else
                {
                    send_ack((uint16_t)(hdr[1] | (hdr[2] << 8)), STATUS_CRCERR);
                }
                state = S_SYNC1;//这里CRC校验失败没有要求重传
            }
            break;
        }
    }
}