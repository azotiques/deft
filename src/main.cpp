#include <cstdlib>
#include <string>

#include "lib/persistencestore.h"
#include "lib/socket.h"
#include "notificationhub.h"
#include "util.h"

int main(int argc, char* argv[]) {
  const char* env_port = std::getenv("DEFT_PORT");
  int port = (argc > 1) ? std::stoi(argv[1])
                        : (env_port ? std::stoi(env_port) : 5732);

  deft::notification_hub hub;
  deft::PersistenceStore store(
      [&hub](const std::string& type, const std::string& key) {
        hub.notify(type, key, deft::send_message);
      });
  deft::server server(port, store, hub);
  server.start();
}
