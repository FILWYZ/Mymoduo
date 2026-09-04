#include "RpcClient.h"
#include <cstdlib>
#include <iostream>
#include <string>

void callAndPrint(RpcClient* client,
                  const std::string& service,
                  const std::string& method,
                  const std::string& payload) {
    std::string response;
    std::string error;
    bool ok = client->call(service, method, payload, &response, &error);
    if (ok) {
        std::cout << service << "." << method << "(" << payload << ") => "
                  << response << std::endl;
    } else {
        std::cout << service << "." << method << " failed: " << error << std::endl;
    }
}

int main(int argc, char* argv[]) {
    std::string host = "127.0.0.1";
    int port = 8080;

    if (argc >= 2) {
        host = argv[1];
    }
    if (argc >= 3) {
        port = std::atoi(argv[2]);
    }

    RpcClient client(host, port);
    if (!client.connect()) {
        return 1;
    }

    callAndPrint(&client, "Calculator", "Add", "3 5");
    callAndPrint(&client, "Echo", "Repeat", "hello reactor rpc");
    callAndPrint(&client, "Calculator", "Sub", "8 2");
    return 0;
}
