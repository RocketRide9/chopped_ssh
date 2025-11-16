#include <cstdio>
#include <format>
#include <iostream>
#include <sys/socket.h>
#include <thread>
#include <mutex>

#include "shared.hpp"

#define PROJECT_NAME "my_ssh_client"

std::mutex mtx_socket;

void task_send(int client_fd) {
    while(true) {
        std::string cmd;
        char c;
        bool slash = false;
        bool enter = false;
        bool exit_cond = false;
        do {
            c = fgetc(stdin);
            enter = c == '\n';
            exit_cond = enter && !slash;
            slash = c == '\\';
            
            cmd += c;
        } while (!exit_cond);
        
        // std::lock_guard l(mtx_socket);
        std::cout << std::format("<< `{}`", cmd) << std::endl;
        socket_send(client_fd, cmd, MsgType::COMMAND);
    }
}

void task_read(int client_fd) {
    while(true) {
        // std::lock_guard l(mtx_socket);
        auto resp = socket_read(client_fd);
        std::cout << std::format(">> `{}`", resp) << std::endl;
        // std::cout << resp << std::flush;
    }
}

int main(int argc, char **argv) {
    if(argc != 1) {
        std::cout << argv[0] <<  "takes no arguments.\n";
        return 1;
    }
    
    auto client_fd = socket(AF_INET, SOCK_STREAM, 0);
    
    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(6969);
    serverAddress.sin_addr.s_addr = INADDR_ANY;
    
    auto err = connect(
        client_fd,
        (sockaddr*)&serverAddress,
        sizeof(serverAddress)
    );
    if (err == -1) {
        handle_error("connect");
    }
    
    std::thread th_read(task_read, client_fd);
    std::thread th_send(task_send, client_fd);
    
    th_read.join();
    th_send.join();
    
    return 0;
}
