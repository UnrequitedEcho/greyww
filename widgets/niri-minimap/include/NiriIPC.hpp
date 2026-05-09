#pragma once

#include <json/json.h>

#include <atomic>
#include <functional>
#include <string>
#include <thread>

class NiriIPC {
   public:
    using Callback = std::function<void(const std::string& event)>;

    ~NiriIPC();
    void subscribe(Callback cb);
    void connect_and_listen();
    void disconnect();
    void send_message(const Json::Value& message);

   private:
    std::vector<Callback> subscribers;
    std::thread ipc_thread;
    std::atomic<bool> running = false;
    int sock = -1;

    void emit(const std::string& message);
    static int connect_socket();
};