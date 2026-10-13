#ifndef G356_SPI_H
#define G356_SPI_H
/* Optional SPI command client. Each callback is exactly one complete CS transaction.
 * Caller supplies Mode 0, CS setup/gap, and transfers every requested byte.
 * Invoke from one task only; no concurrent requests on this handle. */
#include "g356_wire.h"
typedef int (*G356_SPITransfer)(void *context, const uint8_t *tx, uint8_t *rx, uint16_t size);
typedef void (*G356_SPIDelay)(void *context, uint32_t ms);
typedef struct {
    void *context;
    G356_SPITransfer transfer;
    G356_SPIDelay delay;
    uint16_t sequence;
} G356_SPIClient;
/* 0 accepted; -1 port/argument; -2 timeout (including persistently malformed replies);
 * -4 no cached reply (possible restart: confirm state, do not repeat action);
 * -10-status device rejection. out may be NULL only when response length is zero. */
static inline uint16_t G356_SPIRequest(uint8_t *p, uint8_t op, uint16_t seq,
                                     const uint8_t *payload, uint8_t n) {
    uint16_t crc;
    memcpy(p,"JYSPI",5);p[5]=1;p[6]=op;p[7]=(uint8_t)seq;p[8]=(uint8_t)(seq>>8);p[9]=n;
    if(n)memcpy(p+10,payload,n);
    crc=G356_WireCRC(p,(uint16_t)(10u+n));p[10+n]=(uint8_t)crc;p[11+n]=(uint8_t)(crc>>8);
    return (uint16_t)(12u+n);
}
static inline int G356_SPIExchange(G356_SPIClient *c, uint8_t op,
    const uint8_t *payload, uint8_t n, uint8_t *out, uint16_t capacity, uint16_t *out_size) {
    uint8_t request[51],scratch[51],select[12],zeros[256]={0},reply[256];
    uint16_t request_size,seq,length,poll;
    uint8_t status;
    if(!c || !c->transfer || !c->delay || !out_size || n>39 || (n && !payload) || op>1)return -1;
    *out_size=0;seq=++c->sequence;
    request_size=G356_SPIRequest(request,op,seq,payload,n);
    if(c->transfer(c->context,request,scratch,request_size)<0)return -1;
    G356_SPIRequest(select,2,0,0,0);
    for(poll=0;poll<200;++poll){
        c->delay(c->context,10);
        if(c->transfer(c->context,select,scratch,12)<0 || c->transfer(c->context,zeros,reply,256)<0)return -1;
        if(memcmp(reply,"JYRP\x01",5))continue;
        length=(uint16_t)G356_WireLE(reply+8,2);
        if(length>240 || G356_WireCRC(reply,(uint16_t)(10u+length))!=G356_WireLE(reply+10+length,2))continue;
        status=reply[5];
        if(status==1)continue;
        if(status==4 && op==1)return -4;
        if(status==4 || G356_WireLE(reply+6,2)!=seq){
            if(c->transfer(c->context,request,scratch,request_size)<0)return -1;
            continue;
        }
        if(status)return -10-(int)status;
        if(length>capacity || (length && !out))return -1;
        if(length)memcpy(out,reply+10,length);
        *out_size=length;return 0;
    }
    return -2;
}
#endif
