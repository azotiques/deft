#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "transaction.h"

namespace deft {
class IKeyValueStore {
  struct Entry {
    std::string key;
    std::string value;
    int64_t expires_at;
  };

 public:
  virtual ~IKeyValueStore() = default;

  virtual void put(const std::string& key, const std::string& value,
                   int64_t ttl_sec = 0) = 0;

  virtual std::optional<std::string> get(const std::string& key) = 0;

  virtual bool remove(const std::string& key) = 0;

  virtual void commit(const std::vector<operation>& ops) = 0;
};
}  // namespace deft
