#include "socket.h"

#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <utility>

#include "notificationhub.h"
#include "transaction.h"
#include "util.h"

deft::client::client(int server_port, std::string host)
    : fd(-1), port(server_port), host(std::move(host)) {
  std::cout << "[INFO] Client configured for " << this->host << ":" << port
            << std::endl;
}

void deft::client::start() {
  struct addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;

  struct addrinfo *res = nullptr;
  std::string port_str = std::to_string(port);
  int err = getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res);
  if (err != 0) {
    std::cerr << "getaddrinfo error: " << gai_strerror(err) << std::endl;
    _exit(1);
  }

  for (struct addrinfo *p = res; p != nullptr; p = p->ai_next) {
    fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
    if (fd < 0) {
      continue;
    }
    if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) {
      break;
    }
    close(fd);
    fd = -1;
  }

  freeaddrinfo(res);

  if (fd < 0) {
    perror("Connect error");
    _exit(1);
  }

  std::cout << "[INFO] Connected to " << host << ":" << port << std::endl;
}

bool deft::client::sendb(const std::string &buff) {
  return deft::send_message(fd, buff);
}

std::optional<std::string> deft::client::recvb() {
  return deft::recv_message(fd);
}

deft::client::~client() {
  std::cout << "[INFO] Socket freed" << std::endl;
  if (fd >= 0) {
    close(deft::client::fd);
  }
}

deft::server::server(int port, deft::IKeyValueStore &store,
                     deft::notification_hub &hub)
    : fd(-1), port(port), store(store), hub(hub) {
  std::cout << "[INFO] Server started on port " << port << std::endl;
}

void deft::server::start() {
  if ((deft::server::fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
    perror("Socket error");
    _exit(1);
  }

  int opt = 1;
  if (setsockopt(deft::server::fd, SOL_SOCKET, SO_REUSEADDR, &opt,
                 sizeof(opt)) < 0) {
    perror("Setsockopt error");
    close(fd);
    _exit(1);
  }

  struct sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(deft::server::port);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);

  if ((bind(deft::server::fd, (sockaddr *)&addr, sizeof(addr)) < 0)) {
    perror("Bind error");
    close(deft::server::fd);
    _exit(1);
  }

  if ((listen(deft::server::fd, SOMAXCONN)) < 0) {
    perror("Listen error");
    close(deft::server::fd);
    _exit(1);
  }

  while (true) {
    struct sockaddr_in client_addr = {};
    socklen_t client_len = sizeof(client_addr);

    int cfd = accept(deft::server::fd, (sockaddr *)&client_addr, &client_len);

    if (cfd < 0) {
      perror("Accept error");
      close(deft::server::fd);
    }

    std::thread client_thread(&deft::server::handle_client, this, cfd);

    client_thread.detach();
  }
}

void deft::server::handle_client(int cfd) {
  std::string buff(255, '\0');

  while (true) {
    auto request = deft::receive_request(cfd);

    if (!request) {
      break;
    }

    if (request->command == "BEGIN") {
      if (!deft::send_message(cfd, "OK")) break;

      deft::transaction trans;

      while (true) {
        auto tx_request = deft::receive_request(cfd);

        if (!tx_request) {
          break;
        }

        if (tx_request->command == "PUT") {
          trans.put(tx_request->key, tx_request->value, 0);
          if (!deft::send_message(cfd, "OK")) {
            perror("Send error");
          }
        } else if (tx_request->command == "DEL") {
          trans.remove(tx_request->key);
          if (!deft::send_message(cfd, "OK")) {
            perror("Send error");
          }
        } else if (tx_request->command == "COMMIT") {
          try {
            store.commit(trans.get_operations());
            if (!deft::send_message(cfd, "OK")) {
              perror("Send error");
            }
          } catch (const std::exception &e) {
            if (!deft::send_message(cfd, std::string("ERROR: ") + e.what())) {
              perror("Send error");
            }
          }
          break;
        } else if (tx_request->command == "ROLLBACK") {
          if (!deft::send_message(cfd, "OK")) {
            perror("Send error");
          }
          break;
        } else if (tx_request->command == "PUTEX") {
          trans.put(tx_request->key, tx_request->value, tx_request->expires_at);
          if (!deft::send_message(cfd, "OK")) {
            perror("Send error");
          }
        } else {
          if (!deft::send_message(cfd,
                                  "ERROR: Unsupported transaction command")) {
            perror("Send error");
          }
        }
      }

      continue;
    }

    if (request->command == "PUT") {
      try {
        store.put(request->key, request->value, 0);
        if (!deft::send_message(cfd, "OK")) {
          perror("Send error");
          break;
        }
      } catch (const std::exception &e) {
        if (!deft::send_message(cfd, std::string("ERROR: ") + e.what())) {
          perror("Send error");
          break;
        }
      }
    } else if (request->command == "GET") {
      std::optional<std::string> response = store.get(request->key);

      if (response.has_value()) {
        if (!deft::send_message(cfd, response->data())) {
          perror("Send error");
          break;
        }
      } else {
        std::string error = "ERROR: Key not found";

        if (!deft::send_message(cfd, error.data())) {
          perror("Key not found");
        }
      }
    } else if (request->command == "DEL") {
      std::cout << "DEL reached\n" << std::flush;
      try {
        bool rem = store.remove(request->key);

        if (!deft::send_message(cfd, rem ? "OK" : "NOT_FOUND")) {
          perror("Send error");
          break;
        }
      } catch (const std::exception &e) {
        if (!deft::send_message(cfd, std::string("ERROR: ") + e.what())) {
          perror("Send error");
          break;
        }
      }
    } else if (request->command == "PUTEX") {
      try {
        store.put(request->key, request->value, request->expires_at);
        if (!deft::send_message(cfd, "OK")) {
          perror("Send error");
          break;
        }
      } catch (const std::exception &e) {
        if (!deft::send_message(cfd, std::string("ERROR: ") + e.what())) {
          perror("Send error");
          break;
        }
      }
    } else if (request->command == "SUBSCRIBE") {
      if (request->key.empty()) {
        if (!deft::send_message(cfd, "ERROR: Empty key")) break;
        continue;
      }
      if (!deft::send_message(cfd, "OK")) break;

      hub.subscribe(request->key, cfd);
      while (deft::recv_message(cfd).has_value()) {
      }
      hub.unsubscribe(cfd);
      break;
    } else {
      if (!deft::send_message(cfd, "ERROR: Unknown command")) break;
    }

    buff.resize(255);
  }

  close(cfd);
}

deft::server::~server() {
  std::cout << "[INFO] Socket freed" << std::endl;
  close(deft::server::fd);
}
