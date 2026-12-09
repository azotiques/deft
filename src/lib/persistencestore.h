#pragma once
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>

#include "ikeyvaluestore.h"
#include "transaction.h"

using EventCallback =
    std::function<void(const std::string &type, const std::string &key)>;

namespace deft {
class PersistenceStore : public deft::IKeyValueStore {
 private:
  int64_t now_epoch_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch())
        .count();
  }

  bool timed_out(int64_t expires_at) {
    return expires_at > 0 && now_epoch_ms() >= expires_at;
  }

  struct Entry {
    std::string value;
    int64_t expires_at = 0;
  };

  std::unordered_map<std::string, Entry> data;
  mutable std::mutex mutex_;

  std::condition_variable cv_;
  bool stop_ = false;

  uint32_t crc32(const std::string &s) {
    uint32_t crc = 0xFFFFFFFF;
    for (unsigned char c : s) {
      crc ^= c;
      for (int i = 0; i < 8; ++i) {
        crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
      }
    }
    return ~crc;
  }

  void sweep_loop() {
    std::unique_lock<std::mutex> lock(mutex_);

    while (!stop_) {
      if (cv_.wait_for(lock, std::chrono::milliseconds(500),
                       [this] { return stop_; }))
        break;

      int64_t now = now_epoch_ms();
      std::vector<operation> expired;

      for (const auto &[key, entry] : data) {
        if (entry.expires_at > 0 && now >= entry.expires_at) {
          expired.push_back({"DEL", key, "", 0});
        }
      }

      if (!expired.empty()) {
        commit_locked(expired);
        if (on_event_) {
          lock.unlock();
          for (const auto &op : expired) on_event_("EXPIRED", op.key);
          lock.lock();
        }
      }
    }
  }

  EventCallback on_event_;

  std::thread sweeper_;

 public:
  explicit PersistenceStore(EventCallback on_event = nullptr)
      : on_event_(std::move(on_event)) {
    load();
    sweeper_ = std::thread(&PersistenceStore::sweep_loop, this);
  }

  ~PersistenceStore() {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stop_ = true;
    }
    cv_.notify_one();

    if (sweeper_.joinable()) {
      sweeper_.join();
    }
  }

  void load() {
    std::ifstream file("store.db", std::ios::binary);

    if (!file.is_open()) {
      return;
    }

    std::vector<operation> pending;
    bool in_tx = false;

    uintmax_t last_good_pos = 0;

    std::string command;
    while (file >> command) {
      if (command == "PUT") {
        if (!in_tx) break;
        std::string key;
        int64_t expires_at = 0;
        size_t len = 0;
        if (!(file >> key >> expires_at >> len) || len > 1024 * 1024) break;
        if (file.get() != '\n') break;
        std::string value(len, '\0');
        file.read(value.data(), len);
        if (file.gcount() != static_cast<std::streamsize>(len)) {
          break;
        }

        pending.push_back({"PUT", key, std::move(value), expires_at});
      } else if (command == "DEL") {
        if (!in_tx) break;

        std::string key;
        if (!(file >> key)) break;

        pending.push_back({"DEL", std::move(key), ""});
      } else if (command == "BEGIN") {
        pending.clear();
        in_tx = true;
      } else if (command == "COMMIT") {
        if (!in_tx) break;

        uint32_t expected = 0;
        if (!(file >> expected)) break;
        if (file.get() != '\n') break;

        if (crc32(serialize_ops(pending)) != expected) {
          break;
        }

        apply_ops(pending, data);
        pending.clear();
        in_tx = false;

        auto pos = file.tellg();
        if (pos != -1) {
          last_good_pos = static_cast<uintmax_t>(pos);
        }
      } else {
        break;
      }
    }

    file.close();

    if (std::filesystem::file_size("store.db") > last_good_pos) {
      std::filesystem::resize_file("store.db", last_good_pos);
    }
  }

  std::string serialize_ops(const std::vector<operation> &ops) {
    std::string record = "";

    for (const auto &op : ops) {
      if (op.key.empty()) throw std::invalid_argument("Empty key");

      if (op.command == "PUT") {
        record += "PUT " + op.key + " " + std::to_string(op.expires_at) + " " +
                  std::to_string(op.value.size()) + "\n";
        record += op.value + "\n";
        record += "\n";
      } else if (op.command == "DEL") {
        record += "DEL " + op.key + "\n";
      }
    }
    return record;
  }

  void apply_ops(const std::vector<operation> &ops,
                 std::unordered_map<std::string, Entry> &target) {
    for (const auto &op : ops) {
      if (op.command == "PUT") {
        target[op.key] = Entry{op.value, op.expires_at};
      } else if (op.command == "DEL") {
        target.erase(op.key);
      }
    }
  }

  void commit_locked(const std::vector<operation> &ops) {
    std::string body = serialize_ops(ops);
    uint32_t checksum = crc32(body);

    std::string record =
        "BEGIN\n" + body + "COMMIT " + std::to_string(checksum) + "\n";

    auto temp = data;
    apply_ops(ops, temp);

    std::ofstream file("store.db", std::ios::app | std::ios::binary);
    file << record;
    file.flush();
    if (!file) throw std::runtime_error("Failed to persist transaction");

    data = std::move(temp);
  }

  void commit(const std::vector<operation> &ops) override {
    auto temp = ops;
    {
      std::lock_guard<std::mutex> lock(mutex_);

      int64_t now = now_epoch_ms();

      for (auto &op : temp) {
        if (op.command == "PUT") {
          if (op.expires_at < 0) throw std::invalid_argument("Negative TTL");
          if (op.expires_at > 0) {
            op.expires_at = now + op.expires_at * 1000;
          }
        }
      }

      commit_locked(temp);
    }

    if (on_event_) {
      for (const auto &op : temp) {
        if (op.command == "PUT") on_event_("UPDATED", op.key);
        if (op.command == "DEL") on_event_("DELETED", op.key);
      }
    }
  }

  void put(const std::string &key, const std::string &value,
           int64_t ttl_sec = 0) override {
    if (ttl_sec < 0) throw std::invalid_argument("Negative TTL");

    {
      std::lock_guard<std::mutex> lock(mutex_);

      int64_t expires_at =
          (ttl_sec > 0) ? (now_epoch_ms() + ttl_sec * 1000) : 0;

      commit_locked({{"PUT", key, value, expires_at}});
    }

    if (on_event_) on_event_("UPDATED", key);
  }

  std::optional<std::string> get(const std::string &key) override {
    std::unique_lock<std::mutex> lock(mutex_);

    auto it = data.find(key);

    if (it == data.end()) {
      return std::nullopt;
    }

    if (timed_out(it->second.expires_at)) {
      data.erase(it);
      lock.unlock();
      if (on_event_) on_event_("EXPIRED", key);
      return std::nullopt;
    }

    return it->second.value;
  }

  bool remove(const std::string &key) override {
    std::unique_lock<std::mutex> lock(mutex_);

    if (data.find(key) == data.end()) {
      return false;
    }

    auto it = data.find(key);

    if (it == data.end()) return false;

    if (timed_out(it->second.expires_at)) {
      data.erase(it);
      lock.unlock();
      if (on_event_) on_event_("EXPIRED", key);
      return false;
    }

    commit_locked({{"DEL", key, ""}});
    lock.unlock();

    if (on_event_) on_event_("DELETED", key);
    return true;
  }
};
}  // namespace deft
