#pragma once
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include "ikeyvaluestore.h"

namespace deft {
class InMemoryStore : public deft::IKeyValueStore {
 private:
  std::unordered_map<std::string, std::string> data;
  mutable std::mutex mutex_;

 public:
  void put(const std::string &key, const std::string &value) override {
    std::lock_guard<std::mutex> lock(mutex_);

    data[key] = value;
  }

  std::optional<std::string> get(const std::string &key) override {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = data.find(key);

    if (it == data.end()) {
      return std::nullopt;
    }

    return it->second;
  }

  bool remove(const std::string &key) override { return data.erase(key) > 0; }
};
}  // namespace deft
