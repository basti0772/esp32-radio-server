#pragma once
#include <cerrno>
#include <lwip/sockets.h>

namespace radioio {
struct Send {
    int fd;
    int operator()(const uint8_t* data,size_t size) const {
        if(fd<0) return -1;
        const int n=lwip_send(fd,data,size,MSG_DONTWAIT);
        if(n>0) return n;
        if(n<0 && (errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR)) return 0;
        return -1;
    }
};
}
