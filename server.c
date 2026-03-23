#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <arpa/inet.h>
#include <poll.h>
#include "protocol.h"
#define PORT 8080
#define MAX_BUF (MAX_PAYLOAD+6)
typedef struct { int fd; char user[MAX_USERNAME]; int reg; FILE*fp; char fname[256]; long fbytes; } Client;
static Client clients[MAX_CLIENTS];
static struct pollfd pfds[MAX_CLIENTS+1];
static int nc=0;
static void ts(char*b,size_t l){time_t t=time(NULL);strftime(b,l,"%H:%M:%S",localtime(&t));}
static void spkt(int fd,MsgType t,const char*s){
    Packet p;uint8_t w[MAX_BUF];p.type=t;p.length=(uint16_t)strlen(s);
    memcpy(p.payload,s,p.length);int n=packet_encode(&p,w,sizeof(w));
    if(n>0){ssize_t r=write(fd,w,(size_t)n);(void)r;}
}
static void spkt_raw(int fd,MsgType t,const uint8_t*d,uint16_t l){
    Packet p;uint8_t w[MAX_BUF];p.type=t;p.length=l;memcpy(p.payload,d,l);
    int n=packet_encode(&p,w,sizeof(w));if(n>0){ssize_t r=write(fd,w,(size_t)n);(void)r;}
}
static void bcast(int skip,MsgType t,const char*m){
    for(int i=0;i<nc;i++)if(clients[i].fd!=skip&&clients[i].reg)spkt(clients[i].fd,t,m);
}
static int recvall(int fd,uint8_t*buf,size_t n){
    size_t g=0;while(g<n){ssize_t r=recv(fd,buf+g,n-g,0);if(r<=0)return(int)r;g+=(size_t)r;}return 1;
}
static int rdpkt(int fd,Packet*out){
    uint8_t h[5],w[MAX_BUF];
    int r=recvall(fd,h,5);if(r<0)return r;if(r==0)return 0;
    if(h[0]!=MAGIC0||h[1]!=MAGIC1)return -1;
    uint16_t pl=(uint16_t)((h[3]<<8)|h[4]);if(pl>MAX_PAYLOAD)return -1;
    memcpy(w,h,5);r=recvall(fd,w+5,pl+1);if(r<=0)return r;
    int d=packet_decode(w,5+pl+1,out);return d==0?1:-1;
}
static void addcl(int fd){
    if(nc>=MAX_CLIENTS){close(fd);return;}
    clients[nc].fd=fd;clients[nc].reg=0;clients[nc].fp=NULL;clients[nc].fbytes=0;
    memset(clients[nc].user,0,MAX_USERNAME);
    pfds[nc+1].fd=fd;pfds[nc+1].events=POLLIN;nc++;
    printf("[+] fd=%d connected  total=%d\n",fd,nc);fflush(stdout);
}
static void rmcl(int i){
    char ts_[16],m[128];ts(ts_,sizeof(ts_));
    if(clients[i].reg){
        snprintf(m,sizeof(m),"[%s] ** %s left **",ts_,clients[i].user);
        bcast(clients[i].fd,MSG_SYS,m);
        printf("%s\n",m);fflush(stdout);
    }
    if(clients[i].fp)fclose(clients[i].fp);
    close(clients[i].fd);clients[i]=clients[nc-1];pfds[i+1]=pfds[nc];nc--;
}
static void handle(int i,const Packet*p){
    Client*c=&clients[i];char ts_[16],m[MAX_PAYLOAD+128];ts(ts_,sizeof(ts_));
    if(p->type==MSG_HELLO){
        size_t ul=p->length<(MAX_USERNAME-1)?p->length:(MAX_USERNAME-1);
        memcpy(c->user,p->payload,ul);c->user[ul]=0;c->reg=1;
        snprintf(m,sizeof(m),"[%s] ** %s joined **",ts_,c->user);
        printf("%s\n",m);fflush(stdout);
        bcast(c->fd,MSG_SYS,m);
        char w[128];snprintf(w,sizeof(w),"[%s] Welcome %s! %d online.",ts_,c->user,nc);
        spkt(c->fd,MSG_SYS,w);
    } else if(p->type==MSG_CHAT&&c->reg){
        char t[MAX_PAYLOAD+1];size_t tl=p->length<MAX_PAYLOAD?p->length:MAX_PAYLOAD;
        memcpy(t,p->payload,tl);t[tl]=0;if(tl&&t[tl-1]=='\n')t[--tl]=0;
        snprintf(m,sizeof(m),"[%s] %s: %s",ts_,c->user,t);
        /* broadcast to ALL clients — they display it, no need to puts() here */
        for(int j=0;j<nc;j++)if(clients[j].reg)spkt(clients[j].fd,MSG_BROADCAST,m);
    } else if(p->type==MSG_FILE_START&&c->reg){
        char fn[256];size_t fl=p->length<255?p->length:255;memcpy(fn,p->payload,fl);fn[fl]=0;
        snprintf(c->fname,sizeof(c->fname),"recv_%.249s",fn);c->fp=fopen(c->fname,"wb");c->fbytes=0;
        snprintf(m,sizeof(m),"[%s] ** %s sending: %s **",ts_,c->user,fn);
        printf("%s\n",m);fflush(stdout);bcast(c->fd,MSG_SYS,m);
    } else if(p->type==MSG_FILE_DATA&&c->fp){
        c->fbytes+=(long)fwrite(p->payload,1,p->length,c->fp);
    } else if(p->type==MSG_FILE_END){
        if(c->fp){fclose(c->fp);c->fp=NULL;}
        snprintf(m,sizeof(m),"[%s] ** saved '%s' (%ld B) **",ts_,c->fname,c->fbytes);
        printf("%s\n",m);fflush(stdout);
        bcast(c->fd,MSG_SYS,m);spkt(c->fd,MSG_SYS,m);c->fbytes=0;
    }
    (void)spkt_raw;
}
int main(void){
    int sfd=socket(AF_INET,SOCK_STREAM,0);
    int opt=1;setsockopt(sfd,SOL_SOCKET,SO_REUSEADDR,&opt,sizeof(opt));
    struct sockaddr_in a={.sin_family=AF_INET,.sin_addr.s_addr=INADDR_ANY,.sin_port=htons(PORT)};
    bind(sfd,(struct sockaddr*)&a,sizeof(a));listen(sfd,MAX_CLIENTS);
    pfds[0].fd=sfd;pfds[0].events=POLLIN;
    printf("[server] port %d ready — max %d clients\n",PORT,MAX_CLIENTS);
    for(;;){
        int rdy=poll(pfds,(nfds_t)(nc+1),-1);if(rdy<0){perror("poll");break;}
        if(pfds[0].revents&POLLIN){
            struct sockaddr_in ca;socklen_t cl=sizeof(ca);
            int cfd=accept(sfd,(struct sockaddr*)&ca,&cl);if(cfd>=0)addcl(cfd);
        }
        for(int i=0;i<nc;){
            if(pfds[i+1].revents&(POLLIN|POLLHUP|POLLERR)){
                Packet pkt;int r=rdpkt(clients[i].fd,&pkt);
                if(r<=0){rmcl(i);continue;}handle(i,&pkt);
            }i++;
        }
    }
    close(sfd);return 0;
}
