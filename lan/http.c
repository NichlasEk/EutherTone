/* Small HTTP/1.x frontend to the same et_route ABI as board/bridge.c.
 * Only GET and HEAD are accepted. No ipOS routes or filesystem access. */
#include <string.h>
#include "lwip/tcp.h"
#include "port.h"

struct resource {
    uint32_t type, parent, prev, child, stamp, spare, size;
    const void *data;
};
extern const struct resource *et_route(const char *path);
enum { CLIENTS=5, MAX_BODY=84264, HEADER=256 };
struct client{
    struct tcp_pcb *pcb;
    unsigned idle, used, pos, len, close;
    char request[4096];
    char reply[HEADER+MAX_BODY];
};
static struct client clients[CLIENTS];

static void lost(void *arg,err_t e){
    ((struct client *)arg)->pcb=NULL;
}
static err_t finish(struct client *c,int reset){
    struct tcp_pcb *p=c->pcb;
    c->pcb=NULL;
    tcp_arg(p,NULL);
    tcp_sent(p,NULL);
    tcp_recv(p,NULL);
    tcp_err(p,NULL);
    tcp_poll(p,NULL,0);
    if(!reset && tcp_close(p)==ERR_OK) return ERR_OK;
    tcp_abort(p);
    return ERR_ABRT;
}
static err_t send_more(struct client *c){
    struct tcp_pcb *p=c->pcb;
    while(c->pos!=c->len){
        unsigned n=c->len-c->pos;
        if(n>tcp_sndbuf(p)) n=tcp_sndbuf(p);
        if(!n) break;
        err_t e=tcp_write(p,c->reply+c->pos,n,TCP_WRITE_FLAG_COPY);
        if(e==ERR_MEM) break;
        if(e!=ERR_OK) return finish(c,1);
        c->pos+=n;
    }
    tcp_output(p);
    if(c->pos==c->len && c->close) return finish(c,0);
    return ERR_OK;
}
static err_t sent(void *arg,struct tcp_pcb *p,u16_t n){
    struct client *c=arg;
    c->idle=0;
    return send_more(c);
}
static err_t poll_client(void *arg,struct tcp_pcb *p){
    struct client *c=arg;
    if(++c->idle>=15) return finish(c,c->pos!=c->len);
    return send_more(c);
}

static char *append(char *p,const char *s){
    while(*s) *p++=*s++;
    return p;
}
static char *decimal(char *p,unsigned n){
    if(n>=10) p=decimal(p,n/10);
    *p++='0'+n%10;
    return p;
}
static void reply(struct client *c,const char *status,const char *type,
                  const void *body,unsigned size,int head){
    char *p=c->reply;
    p=append(p,"HTTP/1.1 ");
    p=append(p,status);
    p=append(p,"\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
               "Cross-Origin-Resource-Policy: same-origin\r\nContent-Type: ");
    p=append(p,type);
    p=append(p,"\r\nContent-Length: ");
    p=decimal(p,size);
    p=append(p,c->close?"\r\nConnection: close\r\n\r\n":"\r\nConnection: keep-alive\r\n\r\n");
    if(!head && size){
        /* Capture the game slot while it belongs to this request. A second
         * browser can open the same game while the first is still reading. */
        memcpy(p,body,size);
        p+=size;
    }
    c->pos=0;
    c->len=p-c->reply;
}

static void respond(struct client *c){
    char *line=c->request;
    char *eol=strstr(line,"\r\n");
    const char *path;
    const char *type="text/plain; charset=utf-8";
    const struct resource *r;
    int head=!strncmp(line,"HEAD ",5);
    c->close=1;
    if(!eol || (!head && strncmp(line,"GET ",4))) goto bad;
    *eol=0;
    path=line+(head?5:4);
    if(*path!='/') goto bad;
    char *version=strchr(path,' ');
    if(!version) goto bad;
    *version++=0;
    if(!strcmp(version,"HTTP/1.1")) c->close=0;
    else if(strcmp(version,"HTTP/1.0")) goto bad;
    for(char *s=eol+2; *s && *s!='\r';){
        char *end=strstr(s,"\r\n");
        if(!end) goto bad;
        *end=0;
        if(!lwip_strnicmp(s,"Connection: close",17)) c->close=1;
        if(!lwip_strnicmp(s,"Transfer-Encoding:",18) ||
           !lwip_strnicmp(s,"Content-Length:",15)) goto bad;
        s=end+2;
    }
    if(!strcmp(path,"/") || !strcmp(path,"/tone.html")){
        path="/tone.html";
        type="text/html; charset=utf-8";
    } else if(!strcmp(path,"/tone.txt")){
        type="text/plain; charset=utf-8";
    } else if(!head && !strncmp(path,"/et",3) && strlen(path)==23){
        type="application/octet-stream";
    } else goto missing;
    r=et_route(path);
    if(!r || !r->data || r->size>MAX_BODY) goto missing;
    reply(c,"200 OK",type,r->data,r->size,head);
    return;
missing:
    reply(c,"404 Not Found","text/plain","404\n",4,head);
    return;
bad:
    c->close=1;
    reply(c,"400 Bad Request","text/plain","400\n",4,head);
}

static err_t received(void *arg,struct tcp_pcb *pcb,struct pbuf *p,err_t err){
    struct client *c=arg;
    if(!p){
        c->close=1;
        return send_more(c);
    }
    unsigned n=p->tot_len;
    if(err!=ERR_OK || c->len!=c->pos || n>=sizeof c->request-c->used ||
       pbuf_copy_partial(p,c->request+c->used,n,0)!=n){
        pbuf_free(p);
        return finish(c,1);
    }
    pbuf_free(p);
    tcp_recved(pcb,n);
    c->idle=0;
    c->used+=n;
    c->request[c->used]=0;
    char *end=strstr(c->request,"\r\n\r\n");
    if(!end) return ERR_OK;
    if(end+4!=c->request+c->used) return finish(c,1);
    respond(c);
    c->used=0;
    return send_more(c);
}
static err_t accept_client(void *arg,struct tcp_pcb *p,err_t err){
    if(!p || err!=ERR_OK) return ERR_VAL;
    for(unsigned i=0;i<CLIENTS;++i){
        struct client *c=&clients[i];
        if(c->pcb) continue;
        c->pcb=p;
        c->idle=c->used=c->pos=c->len=c->close=0;
        tcp_arg(p,c);
        tcp_nagle_disable(p);
        tcp_recv(p,received);
        tcp_sent(p,sent);
        tcp_err(p,lost);
        tcp_poll(p,poll_client,2);
        return ERR_OK;
    }
    return ERR_MEM;
}
void http_init(void){
    struct tcp_pcb *p=tcp_new();
    if(!p || tcp_bind(p,IP_ADDR_ANY,80)!=ERR_OK || !(p=tcp_listen(p)))
        et_assert("listen");
    tcp_accept(p,accept_client);
}
