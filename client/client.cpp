#include "client.h"
#include "../common/skey_utils.h"

string client::read_msg() {
    uint32_t length_network;
    int bytes_read = recv(sock_fd, &length_network, sizeof(length_network), 0);
    if (bytes_read != sizeof(length_network)) {
        throw runtime_error("Failed to read message length");
    }

    uint32_t length = ntohl(length_network);

    vector<char> buffer(length);
    bytes_read = recv(sock_fd, buffer.data(), length, 0);
    if (bytes_read != length) {
        throw runtime_error("Failed to read JSON data");
    }

    return string(buffer.begin(), buffer.end());
}
    
void client::write_msg(const json& message) {
    string message_str = message.dump();
    uint32_t length = htonl(message_str.length());

    send(sock_fd, &length, sizeof(length), 0);
    send(sock_fd, message_str.c_str(), message_str.length(), 0);
}

bool client::conn() {
    // Создание сокета
    sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd == -1) {
        cerr << "Socket creation failed" << '\n';
        return false;
    }

    // Настройка адреса сервера
    struct sockaddr_in serv_addr;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    if (inet_pton(AF_INET, SERVER_IP, &serv_addr.sin_addr) <= 0) {
        cerr << "Invalid address\n";
        return false;
    }

    // Подключение к серверу
    if (connect(sock_fd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        cerr << "Connection failed\n";
        return false;
    }

    cout << "Connected to server " << SERVER_IP << ":" << PORT << '\n';
    return true;
}
    
bool client::init(const string& username, const string& secret) {
    json request = {
        {"action", "init"},
        {"username", username}
    };

    write_msg(request);
    cout << "Sent initialization request\n";

    string response_str = read_msg();
    json response = json::parse(response_str);
    cout << "Server response: " << response.dump() << '\n';

    if (response["type"] == "error") {
        cout << "Initialization failed: " << response["message"] << '\n';
        return false;
    }

    int seq = response["seq"];
    string seed = response["seed"];

    string first_otp = SKeyUtils::generateHash(seed, secret, seq);
    string first_otp_words = SKeyUtils::hexToWords(first_otp);
    string otp = SKeyUtils::generateHash(seed, secret, --seq);
    string otp_words = SKeyUtils::hexToWords(otp);

    cout << "Generated f_OTP (hex): " << first_otp << '\n';
    cout << "Generated f_OTP (words): " << first_otp_words << '\n';
    cout << "Generated OTP (hex): " << otp << '\n';
    cout << "Generated OTP (words): " << otp_words << '\n';

    request = {
        {"otp", first_otp}
    };
    write_msg(request);

    response_str = read_msg();
    response = json::parse(response_str);

    return response["type"] == "initialized";
}

bool client::key_init(const string& username, const string& secret, const string& seed, int& seq) {
    json request = {
        {"action", "keyinit"},
        {"username", username}
    };
    write_msg(request);
    cout << "Sent key_initialization request\n";

    string first_otp = SKeyUtils::generateHash(seed, secret, seq);
    string first_otp_words = SKeyUtils::hexToWords(first_otp);
    string otp = SKeyUtils::generateHash(seed, secret, --seq);
    string otp_words = SKeyUtils::hexToWords(otp);
    
    cout << "Generated f_OTP (hex): " << first_otp << '\n';
    cout << "Generated f_OTP (words): " << first_otp_words << '\n';
    cout << "Generated OTP (hex): " << otp << '\n';
    cout << "Generated OTP (words): " << otp_words << '\n';

    request = {
        {"seed", seed},
        {"seq", seq},
        {"otp", first_otp}
    };
    write_msg(request);

    string response_str = read_msg();
    json response = json::parse(response_str);

    cout << "Server response: " << response.dump() << '\n';
    return response["type"] == "key_initialized";
}

bool client::auth(const string& username, const string& secret, const string& otp_words) {
    json request = {
        {"action", "auth"},
        {"username", username}
    };

    write_msg(request);
    cout << "Sent authentication request\n";

    string response_str = read_msg();
    json challenge = json::parse(response_str);
    cout << "Challenge received: " << challenge.dump() << '\n';

    if (challenge["type"] == "error") {
        cout << "Authentication failed: " << challenge["message"] << '\n';
        return false;
    }

    if (challenge["type"] == "challenge") {
        string otp;
        try {
            otp = SKeyUtils::wordsToHex(otp_words);
            cout << "Converted OTP (hex): " << otp << '\n';
        } catch (const exception& e) {
            cout << "Error converting OTP words: " << e.what() << '\n';
            return false;
        }
        
        json otp_resp = {
            {"otp", otp}
        };

        write_msg(otp_resp);
        cout << "Sent OTP response\n";

        string response_str = read_msg();
        json response = json::parse(response_str);
        cout << "Authentication result: " << response.dump() << '\n';

        if (response["type"] == "success" && challenge["seq"] > 1) {
            int new_seq = challenge["seq"];
            string seed = challenge["seed"];
            
            cout << "\n=== NEXT OTP ===\n";
            cout << "Sequence: " << new_seq << '\n';
            cout << "Seed: " << seed << '\n';

            new_seq--;
            string next_otp = SKeyUtils::generateHash(seed, secret, new_seq);
            string next_otp_words = SKeyUtils::hexToWords(next_otp);
            
            cout << "Next OTP (hex): " << next_otp << '\n';
            cout << "Next OTP (words): " << next_otp_words << '\n';
        } else if (response["type"] == "success" && challenge["seq"] <= 1) {
            cout << "Sequence exhausted. Can't generate new OTP. Please use keyinit\n";
        }
        
        return response["type"] == "success";
    }
    
    cout << "Unexpected response from server\n";
    return false;
}
    
void client::disconn() {
    json request = {
        {"action", "exit"}
    };
    write_msg(request);
}