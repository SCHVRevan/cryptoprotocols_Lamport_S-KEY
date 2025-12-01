#include "server.h"

int main() {
    server server;
    srand(time(NULL));
    
    if (!server.start()) {
        return 1;
    }
    
    server.run();
    
    return 0;
}