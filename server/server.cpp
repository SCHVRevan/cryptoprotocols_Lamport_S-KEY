#include "server.h"
#include "../common/skey_utils.h"

unordered_map<string, user_data> users;

void server::load_users() {
    ifstream file(USERS_FILE);
    if (!file.is_open()) {
        cout << "Users file not found, starting with empty user database\n";
        return;
    }

    try {
        json users_json;
        file >> users_json;
        
        for (auto& [username, user_data_json] : users_json.items()) {
            user_data user;
            user.last_otp = user_data_json["last_otp"];
            user.seq = user_data_json["seq"];
            user.seed = user_data_json["seed"];
            users[username] = user;
        }
        
        cout << "Loaded " << users.size() << " users from " << USERS_FILE << '\n';
    } catch (const exception& e) {
        cerr << "Error loading users from file: " << e.what() << '\n';
    }
}

void server::save_users() {
    try {
        json users_json;
        
        for (const auto& [username, user] : users) {
            users_json[username] = {
                {"last_otp", user.last_otp},
                {"seq", user.seq},
                {"seed", user.seed}
            };
        }
        
        ofstream file(USERS_FILE);
        file << users_json.dump(4);
        cout << "Saved " << users.size() << " users to " << USERS_FILE << '\n';
    } catch (const exception& e) {
        cerr << "Error saving users to file: " << e.what() << '\n';
    }
}

string server::read_msg(int client_fd) {
    uint32_t length_network;
    int bytes_read = recv(client_fd, &length_network, sizeof(length_network), 0);

    if (bytes_read != sizeof(length_network)) {
        throw runtime_error("Failed to read message length\n");
    }

    // Convert from network byte order
    uint32_t length = ntohl(length_network);
    vector<char> buffer(length);
    bytes_read = recv(client_fd, buffer.data(), length, 0);

    if (bytes_read != length) {
        throw runtime_error("Failed to read data\n");
    }

    return string(buffer.begin(), buffer.end());
}
    
void server::write_msg(int client_fd, const json& message) {
    string message_str = message.dump();
    uint32_t length = htonl(message_str.length());

    send(client_fd, &length, sizeof(length), 0);
    send(client_fd, message_str.c_str(), message_str.length(), 0);
}

bool server::start() {
    load_users();
    
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        cerr << "Socket creation failed\n";
        return false;
    }

    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        cerr << "Setsockopt failed\n";
        return false;
    }

    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        cerr << "Bind failed\n";
        return false;
    }
    if (listen(server_fd, 3) < 0) {
        cerr << "Listen failed\n";
        return false;
    }
 
    cout << "Server listening on port " << PORT << '\n';
    return true;
}
    
void server::run() {
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
        
    while (true) {
        cout << "Waiting for connection...\n";
            
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);
        if (client_fd < 0) {
            cerr << "Accept failed\n";
            continue;
        }
            
        cout << "Client connected: " << inet_ntoa(client_addr.sin_addr) << ":" << ntohs(client_addr.sin_port) << '\n';
        handle(client_fd);

        close(client_fd);
        cout << "Client disconnected\n\n";

        save_users();
    }
}

string server::seed_gen() {
    const string chars = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<> dis(0, chars.size() - 1);

    string seed;
    for (int i = 0; i < 8; ++i) {
        seed += chars[dis(gen)];
    }
    return seed;
}

void server::handle(int client_fd) {
    try {
        while (true) {
            string request_str = read_msg(client_fd);
            json request = json::parse(request_str);
            cout << "Received: " << request.dump() << '\n';

            string action = request.value("action", "");
            string username = request.value("username", "");

            json response;

            if (action == "init") {
                if (users.find(username) != users.end()) {
                    response = {
                        {"type", "error"},
                        {"message", "User already exists. Use keyinit to reinitialize"}
                    };
                    write_msg(client_fd, response);
                    cout << "User already exists: " << username << '\n';
                    continue;
                }
                
                int seq = 500 + random()%(500);
                string seed = seed_gen();
                response = {
                    {"seq", seq},
                    {"seed", seed}
                };
                write_msg(client_fd, response);
                cout << "Sent: " << response.dump() << '\n';

                request_str = read_msg(client_fd);
                request = json::parse(request_str);
                cout << "Received: " << request.dump() << '\n';

                string otp = request["otp"];

                users[username] = {otp, --seq, seed};

                response = {
                    {"type", "initialized"},
                    {"message", "User " + username + " initialized successfully"}
                };
                write_msg(client_fd, response);
                cout << "Sent: " << response.dump() << '\n';
                
            } else if (action == "keyinit") {
                request_str = read_msg(client_fd);
                request = json::parse(request_str);
                cout << "Received keyinit params: " << request.dump() << '\n';

                string seed = request["seed"];
                string otp = request["otp"];
                int seq = request["seq"];

                users[username] = {otp, seq, seed};

                response = {
                    {"type", "key_initialized"},
                    {"message", "Key initialized for user " + username}
                };
                write_msg(client_fd, response);
                cout << "Sent: " << response.dump() << '\n';
                
            } else if (action == "auth") {
                if (users.find(username) == users.end()) {
                    response = {
                        {"type", "error"},
                        {"message", "User not found"}
                    };
                    write_msg(client_fd, response);
                    continue;
                }

                user_data& user = users[username];
                if (user.seq < 1) {
                    response = {
                        {"type", "error"}, 
                        {"message", "Sequence exhausted. Please reinitialize with keyinit."}
                    };
                    write_msg(client_fd, response);
                    continue;
                }

                response = {
                    {"type", "challenge"},
                    {"seq", user.seq},
                    {"seed", user.seed}
                };

                write_msg(client_fd, response);
                cout << "Sent challenge: " << response.dump() << '\n';

                request_str = read_msg(client_fd);
                request = json::parse(request_str);
                cout << "Received otp: " << request.dump() << '\n';

                string received_otp = request["otp"];
                string otp_resv = SKeyUtils::computeMD5(received_otp);
                otp_resv = SKeyUtils::md5To64Bit(otp_resv);

                string otp_resv_words = SKeyUtils::hexToWords(otp_resv);
                cout << "OTP check (hex): " << otp_resv << '\n';
                cout << "OTP check (words): " << otp_resv_words << '\n';

                if (otp_resv == user.last_otp) {
                    user.seq--;
                    user.last_otp = received_otp;
                    response = {
                        {"type", "success"},
                        {"message", "Authentication successful"}
                    };
                    cout << "Authentication SUCCESS for " << username << ", new sequence: " << user.seq << '\n';
                } else {
                    response = {
                        {"type", "failure"},
                        {"message", "Invalid OTP"}
                    };
                    cout << "Authentication FAILED for " << username << '\n';
                }
                write_msg(client_fd, response);
                cout << "Sent auth result: " << response.dump() << '\n';
            } else if (action == "exit") {
                break;
            } else {
                response = {
                    {"type", "error"},
                    {"message", "Unknown action"}
                };
                write_msg(client_fd, response);
            }
        }
    } catch (const exception& e) {
        cerr << "Client handling error: " << e.what() << '\n';
        try {
            json error_response = {
                {"type", "error"},
                {"message", "Internal server error"}
            };
            write_msg(client_fd, error_response);
        } catch (...) {}
    }
}