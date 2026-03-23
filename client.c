#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <libgen.h>
#include "protocol.h"
#define PORT 8080
#define MAX_BUF (MAX_PAYLOAD+6)
static int g_sock;
static void spkt(MsgType t,const char*s){
    Packet p;uint8_t w[MAX_BUF];p.type=t;p.length=(uint16_t)strlen(s);
    memcpy(p.payload,s,p.length);int n=packet_encode(&p,w,sizeof(w));
    if(n>0){ssize_t r=write(g_sock,w,(size_t)n);(void)r;}
}
static void spkt_raw(MsgType t,const uint8_t*d,uint16_t l){
    Packet p;uint8_t w[MAX_BUF];p.type=t;p.length=l;memcpy(p.payload,d,l);
    int n=packet_encode(&p,w,sizeof(w));if(n>0){ssize_t r=write(g_sock,w,(size_t)n);(void)r;}
}
static void send_file(const char*path){
    FILE*fp=fopen(path,"rb");if(!fp){printf("[!] cannot open %s\n",path);return;}
    char tmp[512];strncpy(tmp,path,511);tmp[511]=0;char*fn=basename(tmp);
    spkt(MSG_FILE_START,fn);
    uint8_t ch[FILE_CHUNK_SIZE];size_t tot=0,n;
    while((n=fread(ch,1,FILE_CHUNK_SIZE,fp))>0){spkt_raw(MSG_FILE_DATA,ch,(uint16_t)n);tot+=n;}
    fclose(fp);spkt(MSG_FILE_END,fn);printf("[*] sent '%s' (%zu B)\n",fn,tot);
}
static int recvall(uint8_t*buf,size_t n){
    size_t g=0;while(g<n){ssize_t r=recv(g_sock,buf+g,n-g,0);if(r<=0)return(int)r;g+=(size_t)r;}return 1;
}
static int rdpkt(Packet*out){
    uint8_t h[5],w[MAX_BUF];
    int r=recvall(h,5);if(r<=0)return r;
    if(h[0]!=MAGIC0||h[1]!=MAGIC1)return -1;
    uint16_t pl=(uint16_t)((h[3]<<8)|h[4]);if(pl>MAX_PAYLOAD)return -1;
    memcpy(w,h,5);r=recvall(w+5,pl+1);if(r<=0)return r;
    int d=packet_decode(w,5+pl+1,out);return d==0?1:-1;
}
static void*recv_th(void*a){
    (void)a;Packet p;
    while(1){
        int r=rdpkt(&p);
        if(r<=0){printf("\r\033[K[!] disconnected\n");fflush(stdout);exit(0);}
        char t[MAX_PAYLOAD+1];size_t tl=p.length<MAX_PAYLOAD?p.length:MAX_PAYLOAD;
        memcpy(t,p.payload,tl);t[tl]=0;
        if(p.type==MSG_BROADCAST||p.type==MSG_SYS){
            printf("\r\033[K%s\n[You]: ",t);fflush(stdout);
        }
    }return NULL;
}
int main(int argc,char*argv[]){
    const char*ip=argc>=2?argv[1]:"127.0.0.1";
    g_sock=socket(AF_INET,SOCK_STREAM,0);
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(PORT)};
    if(inet_pton(AF_INET,ip,&a.sin_addr)<=0){perror("inet_pton");return 1;}
    if(connect(g_sock,(struct sockaddr*)&a,sizeof(a))<0){perror("connect");return 1;}
    printf("Connected!\nEnter username: ");fflush(stdout);
    char user[MAX_USERNAME];
    if(!fgets(user,sizeof(user),stdin))return 1;
    user[strcspn(user,"\n")]=0;spkt(MSG_HELLO,user);
    pthread_t rt;pthread_create(&rt,NULL,recv_th,NULL);
    char line[MAX_PAYLOAD];
    while(1){
        printf("[You]: ");fflush(stdout);
        if(!fgets(line,sizeof(line),stdin))break;
        line[strcspn(line,"\n")]=0;if(!strlen(line))continue;
        if(!strcmp(line,"/quit"))break;
        if(!strncmp(line,"/file ",6))send_file(line+6);
        else spkt(MSG_CHAT,line);
    }
    close(g_sock);return 0;
}
