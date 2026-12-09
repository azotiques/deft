#include "lib/persistencestore.h"
#include "lib/socket.h"
#include "notificationhub.h"
#include "util.h"

int main() {
  deft::notification_hub hub;
  deft::PersistenceStore store(
      [&hub](const std::string& type, const std::string& key) {
        hub.notify(type, key, deft::send_message);
      });
  deft::server server(5732, store, hub);
  server.start();
}
