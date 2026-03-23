#ifndef PROTOCOL_H
#define PROTOCOL_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define MAGIC0 0xEB
#define MAGIC1 0xCC
#define MAX_PAYLOAD 4096
#define MAX_USERNAME 32
#define MAX_CLIENTS 16
#define FILE_CHUNK_SIZE 2048
typedef enum __attribute__((packed)) {
    MSG_HELLO=0x01, MSG_CHAT=0x02, MSG_BROADCAST=0x03,
    MSG_FILE_START=0x04, MSG_FILE_DATA=0x05, MSG_FILE_END=0x06, MSG_SYS=0x07,
} MsgType;
typedef struct { MsgType type; uint16_t length; uint8_t payload[MAX_PAYLOAD]; } Packet;
static inline uint8_t crc8(const uint8_t *d, size_t n) {
    uint8_t c=0; for(size_t i=0;i<n;i++){c^=d[i];for(int b=0;b<8;b++)c=(c&0x80)?(uint8_t)((c<<1)^0x07):(uint8_t)(c<<1);} return c;
}
static inline int packet_encode(const Packet *p, uint8_t *o, size_t ol) {
    size_t t=5+p->length+1; if(t>ol)return -1;
    o[0]=MAGIC0;o[1]=MAGIC1;o[2]=(uint8_t)p->type;
    o[3]=(uint8_t)(p->length>>8);o[4]=(uint8_t)(p->length&0xFF);
    memcpy(o+5,p->payload,p->length);o[5+p->length]=crc8(o,5+p->length);
    return (int)t;
}
static inline int packet_decode(const uint8_t *in, size_t n, Packet *p) {
    if(n<6)return -1;
    if(in[0]!=MAGIC0||in[1]!=MAGIC1)return -1;
    p->type=(MsgType)in[2];p->length=(uint16_t)((in[3]<<8)|in[4]);
    if(p->length>MAX_PAYLOAD||n<(size_t)(5+p->length+1))return -1;
    if(in[5+p->length]!=crc8(in,5+p->length))return -1;
    memcpy(p->payload,in+5,p->length);return 0;
}
#endif
