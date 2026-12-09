#pragma once
#include <string>

#include "ikeyvaluestore.h"
#include "notificationhub.h"

namespace deft {
class server {
  int fd;
  int port;
  deft::IKeyValueStore &store;
  deft::notification_hub &hub;

 public:
  /**
   * Creates a TCP connection on localhost to the specified port for the server
   *
   * @param port The server's port
   * @param store The server's selected key value store
   */
  server(int port, deft::IKeyValueStore &store, deft::notification_hub &hub);
  /**
   * Starts the server
   */
  void start();
  /**
   * Helper method, checks if we're sending all the data
   *
   * @param fd The socket's file descriptor
   * @param data The buffer
   * @param length The buffer's length
   */
  bool send_all(int fd, const char *data, size_t length);
  /**
   * Method for receiving data from the client file descriptor
   *
   * @param cfd The client's file descriptor
   */
  std::string receive(int cfd);
  /**
   * Method for handling the client
   *
   * @param cfd The client's file descriptor
   */
  void handle_client(int cfd);
  ~server();
};

class client {
  int fd;
  int port;

 public:
  /**
   * Creates a TCP connection on localhost to the specified port for the client
   *
   * @param server_port The server's port
   */
  client(int server_port);
  /**
   * Starts the client
   */
  void start();
  /**
   * Helper method for sending a buffer to the server
   *
   * @param buff The buffer
   */
  bool sendb(const std::string &buff);
  /**
   * Helper method for receiving a buffer from the server
   */
  std::optional<std::string> recvb();
  ~client();
};
}  // namespace deft
