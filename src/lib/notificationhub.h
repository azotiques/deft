#pragma once

#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace deft {
class notification_hub {
 private:
  std::unordered_map<std::string, std::unordered_set<int>> subs_;
  std::mutex mutex_;

 public:
  notification_hub() {}

  void subscribe(const std::string& key, int cfd) {
    std::lock_guard<std::mutex> lock(mutex_);
    subs_[key].insert(cfd);
  }

  void unsubscribe(int cfd) {
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto it = subs_.begin(); it != subs_.end();) {
      it->second.erase(cfd);

      if (it->second.empty())
        it = subs_.erase(it);
      else
        ++it;
    }
  }

  void notify(const std::string& type, const std::string& key, auto&& send_fn) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string msg = "EVENT " + type + " " + key;

    auto send_to_topic = [&](const std::string& topic) {
      auto it = subs_.find(topic);
      if (it == subs_.end()) return;

      for (auto fd_it = it->second.begin(); fd_it != it->second.end();) {
        if (!send_fn(*fd_it, msg)) {
          fd_it = it->second.erase(fd_it);
        } else {
          ++fd_it;
        }
      }
    };

    send_to_topic(key);
    if (key != "*") send_to_topic("*");
  }
};
}  // namespace deft
