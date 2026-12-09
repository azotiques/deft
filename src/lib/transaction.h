#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct operation {
  std::string command;
  std::string key;
  std::string value;
  int64_t expires_at = 0;
};

namespace deft {
class transaction {
 private:
  std::vector<operation> operations_;

 public:
  void put(const std::string& key, const std::string& value,
           int64_t ttl_sec = 0) {
    operations_.push_back({"PUT", key, value, ttl_sec});
  }

  void remove(const std::string& key) {
    operations_.push_back({"DEL", key, "", 0});
  }

  const std::vector<operation>& get_operations() const { return operations_; }
};
}  // namespace deft
