#include <array>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <sys/socket.h>
#include <fcntl.h>
#include <thread>
#include <unistd.h>
#include <cstring>
#include <format>
#include <pty.h>

#include "shared.hpp"

#define PROJECT_NAME "my_ssh"
 
int fork_pid = -1;

[[nodiscard]]
auto start_shell() -> std::array<int, 2> {
    std::array<int, 2> pipe_read;
    std::array<int, 2> pipe_write;
    if (
        pipe(pipe_read.data()) == -1
        || pipe(pipe_write.data()) == -1
    ) {
        perror("pipe");
    }
    
    // int child_fd;
    // fork_pid = forkpty(&child_fd, nullptr, nullptr, nullptr);
    fork_pid = fork();
    if (fork_pid == -1) {
        handle_error("fork");
    }
    
    if (fork_pid == 0) {
        if(dup2(pipe_read[0], STDIN_FILENO) == -1) {
            handle_error("dup2");
        }
        close(pipe_read[1]);
        
        if(dup2(pipe_write[1], STDOUT_FILENO) == -1) {
            handle_error("dup2");
        }
        close(pipe_write[0]);
        
        // char *const args[] = { "-i", NULL };
        execl("/bin/bash", "-i", NULL);
        handle_error("Couldn't start the shell");
    }
    
    if (close(pipe_read[0]) == -1) {
        handle_error("close");
    }
    if (close(pipe_write[1]) == -1) {
        handle_error("close");
    }
    
    return { pipe_read[1], pipe_write[0] };
}

void intHandler(int) {
    kill(fork_pid, SIGINT);
    
    exit(0);
}

std::mutex mtx_sock;

void task_read(int client_fd, std::array<int, 2> tube) {
    while(true)
    {
        // std::lock_guard l(mtx_sock);
        auto cmd = socket_read(client_fd);
        std::cout << std::format("<< `{}`", cmd) << std::endl;
        write(tube[0], cmd.c_str(), cmd.length());
    }
}

void task_send(int client_fd, std::array<int, 2> tube) {
    while(true)
    {
        // std::lock_guard l(mtx_sock);
        std::string strbuf {};
        char buf[BUFFER_SIZE];
        int read_res = -1;
        do {
            read_res = read(tube[1], buf, BUFFER_SIZE_1);
            if (read_res == -1) {
                handle_error("read");
            }
            buf[read_res] = '\0';
            strbuf += buf;
        } while (read_res > 0);
        std::cout << std::format(">> `{}`", strbuf) << std::endl;
        socket_send(client_fd, strbuf, MsgType::RESPONSE);
    }
}

void server_loop(int client_fd, std::array<int, 2> tube) {
    while(true) {
        char buf[BUFFER_SIZE] = "ls\n";
        
        // std::lock_guard l(mtx_sock);
        auto cmd = socket_read(client_fd);
        std::cout << std::format("<< `{}`", cmd) << std::endl;
        cmd.copy(buf, BUFFER_SIZE_1);
        write(tube[0], cmd.c_str(), cmd.length());
        
        // std::lock_guard l(mtx_sock);
        std::string strbuf {};
        
        int read_res = read(tube[1], buf, BUFFER_SIZE_1);
        if (errno == EWOULDBLOCK) {
            std::cout << "WOULDBLOCK\n";
            continue;
        }
        if (read_res == -1) {
            handle_error("test read");
        }
        
        // do {
        //     read_res = read(tube[1], buf, BUFFER_SIZE_1);
        //     if (read_res == -1) {
        //         handle_error("read");
        //     }
        //     buf[read_res] = '\0';
        //     strbuf += buf;
        // } while (read_res > 0);
        // 
        std::cout << std::format(">> `{}`", buf) << std::endl;
        socket_send(client_fd, strbuf, MsgType::RESPONSE);
    }
}

void task_test(std::array<int, 2> tube) {
    std::string cmd = "ls\n";
    if (write(tube[0], cmd.c_str(), cmd.length()) == -1) {
        handle_error("test write");
    }
    char buf[BUFFER_SIZE] = {};
    
    while (true) {
        int res = read(tube[1], buf, BUFFER_SIZE_1);
    
        if (errno == EWOULDBLOCK) {
            std::cout << "WOULDBLOCK\n";
            usleep(1000);
            continue;
        }
        if (res == -1) {
            handle_error("test read");
        }
        std::cout << buf << std::endl;
        break;
    }
}

int main(int argc, char **argv) {
    if(argc != 1) {
        std::cout << argv[0] <<  "takes no arguments.\n";
        return 1;
    }
    
    struct sigaction act = {};
    act.sa_handler = &intHandler;
    if (false && sigaction(SIGINT, &act, nullptr) == -1)
    {
        handle_error("sigaction");
    }
    
    auto server_fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    
    int one = 1;
    setsockopt(
        server_fd,
        SOL_SOCKET,
        SO_REUSEADDR | SO_REUSEPORT,
        &one,
        sizeof(one)
    );
    
    sockaddr_in serverAddress {};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(6969);
    serverAddress.sin_addr.s_addr = INADDR_ANY;
    
    auto err = bind(
        server_fd,
        (sockaddr *)&serverAddress,
        sizeof(serverAddress)
    );
    if (err == -1) {
        handle_error("bind:" STRINGIZE(__LINE__));
    }
    
    if(listen(server_fd, 2) == -1) {
        handle_error("listen:" STRINGIZE(__LINE__));
    }
    
    sockaddr client_addr;
    socklen_t client_length;
    auto client_fd = accept4(
        server_fd, &client_addr, &client_length,
        SOCK_CLOEXEC
    );
    
    auto tube = start_shell();
    
    fcntl(tube[1], F_SETFL, O_NONBLOCK);
    
    task_test(tube);
    server_loop(client_fd, tube);
    
    // std::thread th_test(task_test, tube);
    // th_test.join();
    
    // std::thread th_read(task_read, client_fd, tube);
    // std::thread th_send(task_send, client_fd, tube);
    
    // char buf[BUFFER_SIZE];
    // int read_res = -1;
    // do {
    //     read_res = read(tube[1], buf, BUFFER_SIZE_1);
    //     if (read_res == -1) {
    //         handle_error("read");
    //     }
    //     buf[read_res] = '\0';
    //     std::cout << buf << std::endl;
    // } while (read_res > 0);
    
    // th_read.join();
    // th_send.join();
    
    std::cout << "This is project " << PROJECT_NAME << ".\n";
    return 0;
}
