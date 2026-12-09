#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

struct request {
  std::string command;
  std::string key;
  std::string value;
  int64_t expires_at = 0;
};

namespace deft {
/**
 * Helper function to atomically save all bytes
 *
 * @param fd Socket file descriptor
 * @param data Buffer
 * @param length Buffer length
 */
bool send_all(int fd, const char *data, size_t length);
/**
 * Helper function to atomically receive all bytes
 *
 * @param fd Socket file descriptor
 * @param data Buffer
 * @param length Buffer length
 */
bool recv_all(int fd, char *data, size_t length);
/**
 * Helper function to send a message with a length-fixed protocol
 *
 * @param fd Socket file descriptor
 * @param message Buffer
 */
bool send_message(int fd, const std::string &message);
/**
 * Helper function to send a message with a length-fixed protocol
 *
 * @param fd Socket file descriptor
 */
std::optional<std::string> recv_message(int fd);
/**
 * Helper function to receive a request
 *
 * @param cfd Client socket file descriptor
 */
std::optional<request> receive_request(int cfd);

}  // namespace deft
