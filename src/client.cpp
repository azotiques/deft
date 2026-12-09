#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#include "lib/socket.h"

int main(int argc, char* argv[]) {
  const char* env_host = std::getenv("DEFT_HOST");
  const char* env_port = std::getenv("DEFT_PORT");

  std::string host = (argc > 1) ? argv[1] : (env_host ? env_host : "127.0.0.1");
  int port = (argc > 2) ? std::stoi(argv[2])
                        : (env_port ? std::stoi(env_port) : 5732);

  auto client = std::make_unique<deft::client>(port, host);
  client->start();

  while (true) {
    std::cout << "> ";
    std::string buff;

    if (!std::getline(std::cin, buff)) {
      break;
    }

    if (buff == "/quit") {
      break;
    }

    if (!client->sendb(buff)) {
      std::cout << "Send failed" << std::endl;
      break;
    }

    auto rec = client->recvb();

    if (!rec.has_value()) {
      std::cout << "Server closed the connection or receive failed"
                << std::endl;
      break;
    }

    std::cout << *rec << "\n";

    if (buff.rfind("SUBSCRIBE", 0) == 0 && *rec == "OK") {
      while (auto ev = client->recvb()) {
        std::cout << *ev << "\n";
      }
    }
  }
}
