#pragma once

#include <iostream>
#include <source_location>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstdio>
#include <unistd.h>
#include <cstdlib>
#include <string>

#define PROJECT_NAME "chopped_ssh"

inline void handle_error(char const* msg, const std::source_location& location = std::source_location::current()) {
    std::cout << location.file_name() << ':' << location.line() << std::endl;
    perror(msg);
    exit(EXIT_FAILURE);
}

#define STRINGIZE_DETAIL(x) #x
#define STRINGIZE(x) STRINGIZE_DETAIL(x)

#define BUFFER_SIZE 20
#define BUFFER_SIZE_1 19

enum class MsgType {
    COMMAND,
    AUTH,
    RESPONSE
};

struct Header {
    MsgType msg_type;
    int parts_count;
};

inline void socket_send(int fd, std::string const& value, MsgType type) {
    char buf[BUFFER_SIZE];
    
    int pages = value.length() / BUFFER_SIZE;
    pages = pages == 0 ? 1 : pages;
    Header header {
        .msg_type = type,
        .parts_count = pages
    };
    send(fd, &header, sizeof(header), 0);
    
    for (int i = 0; i < header.parts_count-1; i++) {
        value.copy(buf, BUFFER_SIZE_1, BUFFER_SIZE_1*i);
        buf[BUFFER_SIZE_1] = 0;
        send(fd, &buf, sizeof(buf), 0);
    }
    
    int ncopied = value.copy(buf, BUFFER_SIZE_1, BUFFER_SIZE_1*(header.parts_count-1));
    buf[ncopied] = 0;
    send(fd, &buf, sizeof(buf), 0);
}

inline std::string socket_read(int fd) {
    Header header {};
    
    int read_res = recv(fd, &header, sizeof(header), 0);
    if (read_res == -1) {
        handle_error("recv");
    }
    if (read_res != sizeof(header)) {
        handle_error("recv size");
    }
    std::string res;
    res.reserve(header.parts_count * BUFFER_SIZE);
    
    char buf[BUFFER_SIZE];
    for (int i = 0; i < header.parts_count; i++) {
        if (recv(fd, &buf, sizeof(buf), 0) == -1) {
            handle_error("recv");
        }
        res += buf;
    }
    
    return res;
}
