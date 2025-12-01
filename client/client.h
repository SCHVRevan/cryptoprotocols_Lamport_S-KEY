#ifndef CLIENT_H
#define CLIENT_H

#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using namespace std;

#define PORT 8080
#define SERVER_IP "127.0.0.1"

class client {
private:
    int sock_fd;
    string read_msg();
    void write_msg(const json& message);

public:
    client() : sock_fd(-1) {}
    
    ~client() {
        if (sock_fd != -1) {
            close(sock_fd);
        }
    }
    
    bool conn();
    bool init(const string& username, const string& secret);
    bool key_init(const string& username, const string& secret, const string& seed, int& seq_num);
    bool auth(const string& username, const string& secret, const string& otp_words);
    void disconn();
};

#endif