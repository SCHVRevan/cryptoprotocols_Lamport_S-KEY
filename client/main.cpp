#include "client.h"
#include <limits>

int main() {
    client client;
    
    if (!client.conn()) {
        return 1;
    }

    int choice;
    
    while (true) {
        cout << "\n1. Initialize user\n2. Authenticate\n3. Keyinit\n4. Exit\n\n> ";
     
        if (!(cin >> choice)) {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "Invalid input. Please enter a number 1-4.\n";
            continue;
        }
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        if (choice < 1 || choice > 4) {
            cout << "Invalid choice. Please select 1-4.\n";
            continue;
        }
        
        if (choice == 4) {
            client.disconn();
            break;
        }
        
        string username, secret;
        cout << "Username: ";
        getline(cin, username);
        cout << "Secret: ";
        getline(cin, secret);
        
        if (choice == 1) {
            client.init(username, secret);
        } else if (choice == 2) {
            string otp;
            cout << "OTP: ";
            getline(cin, otp);
            client.auth(username, secret, otp);
        } else if (choice == 3) {
            string seed;
            cout << "Seed: ";
            getline(cin, seed);
            
            int seq;
            cout << "Sequence: ";
            cin >> seq;
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            
            client.key_init(username, secret, seed, seq);
        }
    }
    
    return 0;
}