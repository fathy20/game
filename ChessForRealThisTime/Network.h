#pragma once
// Multiplayer networking (LAN / direct IP). Facade pattern: NetworkSession hides sockets,
// the selector, the worker thread, the handshake, ping/pong and timeouts behind a few calls.
//
// Architecture: the host runs the authoritative simulation. The client sends its input
// (Command packets) and receives state snapshots. All socket work happens on a worker thread;
// the game thread only pushes and pops packets through a mutex-protected queue, so rendering
// never waits for the network.
#include <SFML/Network.hpp>
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

namespace net
{
// First byte of every packet.
enum class MsgType : std::uint8_t
{
    Hello = 1,      // client -> host: room code
    Welcome = 2,    // host -> client: accepted, carries player index
    Reject = 3,     // host -> client: refused (wrong code / room full), carries reason
    Ready = 4,      // client -> host: client is ready
    Start = 5,      // host -> client: round starts
    Input = 6,      // client -> host: list of commands for this frame
    Snapshot = 7,   // host -> client: world state
    Ping = 8,
    Pong = 9,
    Leave = 10,     // either side: leaving the room
    Pause = 11      // host -> client: paused flag
};

constexpr unsigned short DEFAULT_PORT = 5555;
constexpr int ROOM_CODE_LENGTH = 6;
constexpr int MAX_ROOM_PLAYERS = 2;
constexpr int TIMEOUT_MS = 5000;        // no packet for this long = connection lost
constexpr int PING_INTERVAL_MS = 1000;

// Six characters, no look-alikes (0/O, 1/I). Random per room.
std::string makeRoomCode();
bool isValidRoomCode(const std::string& code);
}

class NetworkSession
{
public:
    enum class Role { None, Host, Client };
    enum class Link { Idle, Listening, Connecting, Connected, Disconnected };

    NetworkSession();
    ~NetworkSession();   // leaves the room and stops the worker thread

    // Host: listens on `port`, creates a room code. Returns false with lastError() on failure.
    bool hostRoom(unsigned short port);
    // Client: connects to ip:port and presents the room code. Non-blocking: poll link() for the result.
    bool joinRoom(const std::string& ip, unsigned short port, const std::string& code);
    void leave();

    // Sends a packet to the other side (queued; the worker thread sends it).
    void send(sf::Packet packet);
    // Returns the next packet from the other side, if any (non-blocking).
    bool poll(sf::Packet& out);

    Role role() const { return role_; }
    Link link() const { return link_.load(); }
    int playerIndex() const { return playerIndex_.load(); }   // 0 = host, 1 = client (-1 before connect)
    std::string roomCode() const { return roomCode_; }
    std::string localAddress() const;
    int latencyMs() const { return latencyMs_.load(); }
    std::string lastError() const;
    bool otherPlayerConnected() const { return otherConnected_.load(); }

private:
    void startWorker();
    void stopWorker();
    void workerLoop();
    void setError(const std::string& message);

    Role role_ = Role::None;
    std::string roomCode_;
    std::string targetIp_;
    unsigned short port_ = net::DEFAULT_PORT;

    std::atomic<Link> link_{ Link::Idle };
    std::atomic<int> playerIndex_{ -1 };
    std::atomic<int> latencyMs_{ 0 };
    std::atomic<bool> otherConnected_{ false };
    std::atomic<bool> running_{ false };
    std::thread worker_;

    mutable std::mutex mutex_;
    std::deque<sf::Packet> outbox_;
    std::deque<sf::Packet> inbox_;
    std::string error_;

    // Worker-thread objects (touched only by the worker after startWorker()).
    sf::TcpListener listener_;
    sf::TcpSocket socket_;
    bool hasSocket_ = false;
    sf::Clock lastReceived_;
    sf::Clock pingClock_;
    sf::Clock pingSent_;
    bool joinRequested_ = false;
};
