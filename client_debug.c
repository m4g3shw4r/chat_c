#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <pthread.h>
#include <arpa/inet.h>
#include "protocol.h"
#define PORT 8080
#define MAX_BUF (MAX_PAYLOAD+6)
static int g_sock;
static void spkt(MsgType t,const char*s){
    Packet p;uint8_t w[MAX_BUF];p.type=t;p.length=(uint16_t)strlen(s);
    memcpy(p.payload,s,p.length);int n=packet_encode(&p,w,sizeof(w));
    if(n>0){ssize_t r=write(g_sock,w,(size_t)n);(void)r;}
}
static int recvall(uint8_t*buf,size_t n){
    size_t g=0;
    while(g<n){
        ssize_t r=recv(g_sock,buf+g,n-g,0);
        fprintf(stderr,"[recv] got %zd bytes (want %zu more)\n",r,n-g);
        if(r<=0)return(int)r;
        g+=(size_t)r;
    }return 1;
}
static int rdpkt(Packet*out){
    uint8_t h[5],w[MAX_BUF];
    fprintf(stderr,"[rdpkt] reading header\n");
    int r=recvall(h,5);if(r<=0){fprintf(stderr,"[rdpkt] header fail r=%d\n",r);return r;}
    fprintf(stderr,"[rdpkt] hdr: %02X %02X %02X %02X %02X\n",h[0],h[1],h[2],h[3],h[4]);
    if(h[0]!=MAGIC0||h[1]!=MAGIC1){fprintf(stderr,"[rdpkt] bad magic\n");return -1;}
    uint16_t pl=(uint16_t)((h[3]<<8)|h[4]);
    fprintf(stderr,"[rdpkt] plen=%d reading payload+crc\n",pl);
    if(pl>MAX_PAYLOAD)return -1;
    memcpy(w,h,5);r=recvall(w+5,pl+1);if(r<=0){fprintf(stderr,"[rdpkt] payload fail\n");return r;}
    int d=packet_decode(w,5+pl+1,out);
    fprintf(stderr,"[rdpkt] decode=%d type=%d\n",d,out->type);
    return d==0?1:-1;
}
static void*recv_th(void*a){
    (void)a;Packet p;
    while(1){
        int r=rdpkt(&p);
        if(r<=0){printf("[!] disconnected r=%d errno=%d\n",r,errno);fflush(stdout);exit(0);}
        char t[MAX_PAYLOAD+1];size_t tl=p.length<MAX_PAYLOAD?p.length:MAX_PAYLOAD;
        memcpy(t,p.payload,tl);t[tl]=0;
        printf("\r\033[K%s\n[You]: ",t);fflush(stdout);
    }return NULL;
}
int main(void){
    g_sock=socket(AF_INET,SOCK_STREAM,0);
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(PORT)};
    inet_pton(AF_INET,"127.0.0.1",&a.sin_addr);
    if(connect(g_sock,(struct sockaddr*)&a,sizeof(a))<0){perror("connect");return 1;}
    printf("Connected!\nEnter username: ");fflush(stdout);
    char user[MAX_USERNAME];
    if(!fgets(user,sizeof(user),stdin))return 1;
    user[strcspn(user,"\n")]=0;
    fprintf(stderr,"[main] sending HELLO '%s'\n",user);
    spkt(MSG_HELLO,user);
    pthread_t rt;pthread_create(&rt,NULL,recv_th,NULL);
    char line[MAX_PAYLOAD];
    while(1){
        printf("[You]: ");fflush(stdout);
        if(!fgets(line,sizeof(line),stdin))break;
        line[strcspn(line,"\n")]=0;if(!strlen(line))continue;
        if(!strcmp(line,"/quit"))break;
        fprintf(stderr,"[main] sending CHAT '%s'\n",line);
        spkt(MSG_CHAT,line);
    }
    close(g_sock);return 0;
}
