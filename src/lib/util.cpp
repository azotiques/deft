#include "util.h"

#include <netinet/in.h>
#include <sys/socket.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <optional>
#include <sstream>
#include <string>

bool deft::recv_all(int fd, char *data, size_t length) {
  size_t total = 0;
  while (total < length) {
    ssize_t received = recv(fd, data + total, length - total, 0);

    if (received < 0) {
      if (errno == EINTR) {
        continue;
      }

      return false;
    }

    if (received == 0) {
      return false;
    }

    total += received;
  }

  return true;
}

bool deft::send_message(int fd, const std::string &message) {
  uint32_t length = htonl(static_cast<uint32_t>(message.size()));

  if (!deft::send_all(fd, reinterpret_cast<const char *>(&length),
                      sizeof(length))) {
    return false;
  }

  return deft::send_all(fd, message.data(), message.size());
}

std::optional<std::string> deft::recv_message(int fd) {
  uint32_t length = 0;

  if (!deft::recv_all(fd, reinterpret_cast<char *>(&length), sizeof(length))) {
    return std::nullopt;
  }

  length = ntohl(length);

  if (length > 1024 * 1024) {
    return std::nullopt;
  }

  std::string message(length, '\0');

  if (!deft::recv_all(fd, message.data(), length)) {
    return std::nullopt;
  }

  return message;
}

bool deft::send_all(int fd, const char *data, size_t length) {
  size_t total = 0;
  while (total < length) {
    ssize_t sent = send(fd, data + total, length - total, MSG_NOSIGNAL);

    if (sent < 0) {
      if (errno == EINTR) {
        continue;
      }

      return false;
    }

    if (sent == 0) {
      return false;
    }

    total += sent;
  }

  return true;
}

std::optional<request> deft::receive_request(int cfd) {
  auto message = deft::recv_message(cfd);

  if (!message) {
    return std::nullopt;
  }

  std::istringstream stream(*message);

  request req;

  stream >> req.command;

  std::transform(req.command.begin(), req.command.end(), req.command.begin(),
                 [](unsigned char c) { return std::toupper(c); });

  if (req.command == "PUTEX") {
    stream >> req.key >> req.expires_at;
  } else {
    stream >> req.key;
  }

  stream >> std::ws;

  req.value.assign(std::istreambuf_iterator<char>(stream),
                   std::istreambuf_iterator<char>());

  return req;
}
