#include <iostream>
#include <memory>

#include "lib/socket.h"

int main() {
  auto client = std::make_unique<deft::client>(5732);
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
