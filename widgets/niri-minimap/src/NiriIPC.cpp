#include <cstring>
#include <iostream>
#include <sys/socket.h>
#include <unistd.h>
#include <sys/un.h>

#include <giomm.h>

#include "NiriIPC.hpp"

NiriIPC::~NiriIPC()
{
    disconnect();
}

void
NiriIPC::subscribe(Callback cb)
{
    subscribers.push_back(cb);
}

void
NiriIPC::connect_and_listen()
{
    if (running)
        return;

    sock = connect_socket();
    if (sock < 0)
        return;

    running = true;

    ipc_thread = std::thread([this]() {
        auto unix_istream = Gio::UnixInputStream::create(sock, true);
        auto unix_ostream = Gio::UnixOutputStream::create(sock, false);
        auto istream = Gio::DataInputStream::create(unix_istream);
        auto ostream = Gio::DataOutputStream::create(unix_ostream);

        if (!ostream->put_string("\"EventStream\"\n") || !ostream->flush()) {
            std::cerr << "Niri IPC: failed to start event stream" << std::endl;
            return;
        }

        std::string message;
        if (!istream->read_line(message) || message != R"({"Ok":"Handled"})") {
            std::cerr << "Niri IPC: failed to start event stream" << std::endl;
            return;
        }

        while (istream->read_line(message)) {
            emit(message);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    });
}

void
NiriIPC::disconnect()
{
    if (!running)
        return;

    running = false;

    if (sock >= 0) {
        close(sock);
        sock = -1;
    }

    if (ipc_thread.joinable())
        ipc_thread.join();
}

void
NiriIPC::send_message(const Json::Value& message)
{
    int sock = connect_socket();
    if (sock < 0)
        return;

    auto unix_ostream = Gio::UnixOutputStream::create(sock, true);
    auto ostream = Gio::DataOutputStream::create(unix_ostream);

    // Niri needs the request on a single line.
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    std::string payload = Json::writeString(builder, message) += '\n';

    if (!ostream->put_string(payload) || !ostream->flush())
        std::cerr << "error writing to niri socket: " << payload << std::endl;
}

void
NiriIPC::emit(const std::string& message)
{
    auto msg = std::make_shared<std::string>(message);

    for (const auto& subscriber : subscribers) {
        // very cursed way to call subscriber in main thread
        g_idle_add(
          [](gpointer data) -> gboolean {
              auto* task = static_cast<std::function<void()>*>(data);
              (*task)();
              delete task;
              return FALSE;
          },
          new std::function<void()>([subscriber, msg]() { subscriber(*msg); }));
    }
}

int
NiriIPC::connect_socket()
{
    const char* socket_path = getenv("NIRI_SOCKET");

    if (socket_path == nullptr) {
        std::cerr << "Niri IPC: NIRI_SOCKET was not set! (Is Niri running?)" << std::endl;
        return -1;
    }

    sockaddr_un addr;
    addr.sun_family = AF_UNIX;
    std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", socket_path);

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        std::cerr << "socketfd failed" << std::endl;
        return -1;
    }

    if (connect(fd, (sockaddr*)&addr, sizeof(addr)) == -1) {
        std::cerr << "unable to connect" << std::endl;
        close(fd);
        return -1;
    }

    return fd;
}