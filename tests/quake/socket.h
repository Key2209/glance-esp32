#pragma once
#ifdef _WIN32
struct sockaddr {
    unsigned short sa_family;
    char sa_data[14];
};
#else
#include <sys/socket.h>
#endif
