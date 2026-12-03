#ifndef __IAP_H
#define __IAP_H

#include <stdint.h>

/* IAP v1: 序号由设备主导的停止等待分块传输。
 * Frame: 0xAA 0x55 | type u8 | seq u16 | len u16 | payload[len] | crc16 u16 (LE)
 * crc16 = CRC-16/CCITT-FALSE over type..payload.
 * types: 1=BEGIN{total u32, crc32 u32, chunk u16}, 2=DATA{raw}, 3=END,
 *        0x81=ACK{status u16 [, got u32, crc32 u32]}
 *
 * status: 0 SUCCESS, 1 CHUNKERR, 2 SEQERR, 3 LENERR, 4 PROGRAMERR,
 *         5 FRAMECRC(帧 CRC16 错，解析层回显该帧 seq),
 *         6 FRAMETYPEERR, 7 ERASEERR, 8 TIMEOUT(seq=0xFFFF, 空闲 30s 未收到任何字节),
 *         9 IMGCRCERR(END 整包 CRC32 不一致，ACK 额外带回 got 与设备算出的 crc32)
 *
 * seq 语义：ACK 里的 seq 永远是"设备下一次想要的帧号"。
 *           上位机收到 ACK 后，直接用这条 ACK 的 seq 作为下一帧的 seq 发送，
 *           不自己维护序号；设备回 SEQERR 时同样按它给的 seq 重新对齐。
 *           0xFFFF 为设备超时退出升级的专用 seq。
 *
 * 超时约束（改任何一个都要成对改）：设备空闲超时 IAP_IDLE_TIMEOUT_MS=30s 必须大于
 * 上位机的 retries × t_data（默认 8 × 1.5s = 12s），否则上位机还在重传时设备已经退出循环。
 */
#define IAP_TYPE_BEGIN  0x01
#define IAP_TYPE_DATA   0x02
#define IAP_TYPE_END    0x03
#define IAP_TYPE_ACK    0x81

#define IAP_MAX_CHUNK   1024

void IAP_Run(void);   /* enters transfer loop; returns only via jump to App */
uint32_t crc32(const uint8_t *p, uint32_t n);
#endif