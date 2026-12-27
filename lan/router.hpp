/* Independent, isolated user-mode Ethernet peer. Host access is limited to
 * a loopback-only forward for the simulated board's HTTP listener. */
#include <slirp/libslirp.h>
#include <arpa/inet.h>
#include <poll.h>
#include <chrono>
#include <csignal>

namespace router {
static volatile sig_atomic_t stopped;
static void finish(int){ stopped=1; }
static int64_t nsec(void *){
    using namespace std::chrono;
    return duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}
static slirp_ssize_t receive(const void *p,size_t n,void *){
    if(n<14 || n>1514 || wire.incoming.size()>=64) return -1;
    auto b=static_cast<const unsigned char *>(p);
    wire.incoming.emplace_back(b,b+n);
    wire.incoming.back().resize(std::max(size_t(60),n)+4,0);
    return n;
}
static void error(const char *msg,void *){fprintf(stderr,"slirp: %s\n",msg);}
static void noop(slirp_os_socket,void *){}
static void notify(void *){}
using Poll=std::vector<pollfd>;
static int add(slirp_os_socket fd,int events,void *arg){
    auto &list=*static_cast<Poll*>(arg);
    short ev=0;
    if(events&SLIRP_POLL_IN) ev|=POLLIN;
    if(events&SLIRP_POLL_OUT) ev|=POLLOUT;
    if(events&SLIRP_POLL_PRI) ev|=POLLPRI;
    list.push_back({fd,ev,0});
    return list.size()-1;
}
static int ready(int id,void *arg){
    short ev=static_cast<Poll*>(arg)->at(id).revents;
    int mask=0;
    if(ev&POLLIN) mask|=SLIRP_POLL_IN;
    if(ev&POLLOUT) mask|=SLIRP_POLL_OUT;
    if(ev&POLLPRI) mask|=SLIRP_POLL_PRI;
    if(ev&(POLLERR|POLLNVAL)) mask|=SLIRP_POLL_ERR;
    if(ev&POLLHUP) mask|=SLIRP_POLL_HUP;
    return mask;
}
static in_addr addr(const char *ip){
    in_addr value;
    if(inet_pton(AF_INET,ip,&value)!=1) abort();
    return value;
}
static int run(Lab& lab){
    SlirpConfig cfg{};
    cfg.version=SLIRP_CONFIG_VERSION_MAX;
    cfg.in_enabled=true;
    cfg.restricted=1;
    cfg.disable_host_loopback=true;
    cfg.disable_dns=true;
    cfg.vnetwork=addr("192.0.2.0");
    cfg.vhost=addr("192.0.2.2");
    cfg.vdhcp_start=addr("192.0.2.15");
    cfg.vnetmask=addr("255.255.255.0");
    cfg.vnameserver=addr("192.0.2.3");
    SlirpCb cb{};
    cb.send_packet=receive;
    cb.guest_error=error;
    cb.clock_get_ns=nsec;
    cb.register_poll_socket=noop;
    cb.unregister_poll_socket=noop;
    cb.notify=notify;
    auto s=slirp_new(&cfg,&cb,nullptr);
    if(!s){fprintf(stderr,"slirp init failed\n");return 2;}
    auto local=addr("127.0.0.1");
    if(slirp_add_hostfwd(s,0,local,5163,cfg.vdhcp_start,80)){
        fprintf(stderr,"could not bind 127.0.0.1 port 5163\n");
        slirp_cleanup(s);
        return 2;
    }
    signal(SIGINT,finish);
    signal(SIGTERM,finish);
    fprintf(stderr,"libslirp %s, isolated IPv4 DHCP\n",slirp_version_string());
    unsigned announcements=0;
    Poll fds;
    int64_t last=nsec(nullptr);
    while(!stopped){
        while(!wire.outgoing.empty()){
            const auto &packet=wire.outgoing.front();
            slirp_input(s,packet.data(),packet.size());
            if(packet[12]==8 && packet[13]==6 && packet[21]==1 &&
               !memcmp(packet.data()+28,&cfg.vdhcp_start,4) &&
               !memcmp(packet.data()+38,&cfg.vdhcp_start,4)){
                if(++announcements==2)
                    fprintf(stderr,"DHCP 192.0.2.15 announced, local HTTP http://127.0.0.1:5163/\n");
            }
            wire.outgoing.pop_front();
        }
        fds.clear();
        uint32_t timeout=0;
        slirp_pollfds_fill_socket(s,&timeout,add,&fds);
        int n=poll(fds.data(),fds.size(),0);
        slirp_pollfds_poll(s,n<0,ready,&fds);
        auto now=nsec(nullptr);
        /* SID runs slower than silicon. Advance the guest clock between
         * frames only. Allow normal protocol timers to run during idle. */
        if(wire.idle()){
            extra+=announcements<2 ? 12000*25 : std::min(int64_t(12000*25),(now-last)*12/1000);
        }
        last=now;
        lab.run(12000);
    }
    lab.report();
    slirp_remove_hostfwd(s,0,local,5163);
    slirp_cleanup(s);
    return 0;
}
}
