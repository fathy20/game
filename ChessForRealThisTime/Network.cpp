#include "Network.h"

#include <random>

namespace net
{
static const char CODE_ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";   // no 0/O or 1/I

std::string makeRoomCode()
{
    static std::mt19937 rng{ std::random_device{}() };
    std::uniform_int_distribution<int> pick(0, static_cast<int>(sizeof(CODE_ALPHABET) - 2));
    std::string code;
    for (int i = 0; i < ROOM_CODE_LENGTH; ++i) code += CODE_ALPHABET[pick(rng)];
    return code;
}

bool isValidRoomCode(const std::string& code)
{
    if (static_cast<int>(code.size()) != ROOM_CODE_LENGTH) return false;
    for (char c : code)
        if (std::string(CODE_ALPHABET).find(c) == std::string::npos) return false;
    return true;
}
}

using Status = sf::Socket::Status;

NetworkSession::NetworkSession() = default;

NetworkSession::~NetworkSession()
{
    leave();
}

std::string NetworkSession::lastError() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return error_;
}

void NetworkSession::setError(const std::string& message)
{
    std::lock_guard<std::mutex> lock(mutex_);
    error_ = message;
}

std::string NetworkSession::localAddress() const
{
    auto address = sf::IpAddress::getLocalAddress();
    return address ? address->toString() : std::string("unknown");
}

bool NetworkSession::hostRoom(unsigned short port)
{
    leave();
    setError("");
    if (listener_.listen(port) != Status::Done)
    {
        setError("Could not open port " + std::to_string(port) +
                 " (already in use, or blocked by the firewall).");
        return false;
    }
    listener_.setBlocking(false);
    role_ = Role::Host;
    port_ = port;
    roomCode_ = net::makeRoomCode();
    playerIndex_ = 0;
    link_ = Link::Listening;
    startWorker();
    return true;
}

bool NetworkSession::joinRoom(const std::string& ip, unsigned short port, const std::string& code)
{
    leave();
    setError("");
    if (!net::isValidRoomCode(code))
    {
        setError("Room codes are 6 characters (letters and digits, no 0, O, 1 or I).");
        return false;
    }
    if (!sf::IpAddress::resolve(ip))
    {
        setError("Invalid IP address: " + ip);
        return false;
    }
    role_ = Role::Client;
    targetIp_ = ip;
    port_ = port;
    roomCode_ = code;
    playerIndex_ = -1;
    link_ = Link::Connecting;
    startWorker();
    return true;
}

void NetworkSession::leave()
{
    if (role_ == Role::None && !running_) return;
    stopWorker();   // closing the socket tells the other side the connection is gone
    role_ = Role::None;
    link_ = Link::Idle;
    playerIndex_ = -1;
    otherConnected_ = false;
    std::lock_guard<std::mutex> lock(mutex_);
    outbox_.clear();
    inbox_.clear();
}

void NetworkSession::send(sf::Packet packet)
{
    std::lock_guard<std::mutex> lock(mutex_);
    outbox_.push_back(std::move(packet));
}

bool NetworkSession::poll(sf::Packet& out)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (inbox_.empty()) return false;
    out = std::move(inbox_.front());
    inbox_.pop_front();
    return true;
}

void NetworkSession::startWorker()
{
    running_ = true;
    worker_ = std::thread(&NetworkSession::workerLoop, this);
}

void NetworkSession::stopWorker()
{
    running_ = false;
    if (worker_.joinable()) worker_.join();
    if (hasSocket_) { socket_.disconnect(); hasSocket_ = false; }
    listener_.close();
}

// Runs on the worker thread. Blocking socket calls are limited to the handshake; everything
// else waits in the selector for at most 10 ms, so the game thread is never blocked.
void NetworkSession::workerLoop()
{
    if (role_ == Role::Client)
    {
        auto address = sf::IpAddress::resolve(targetIp_);
        if (!address || socket_.connect(*address, port_, sf::seconds(5)) != Status::Done)
        {
            setError("Could not reach the host at " + targetIp_ + ":" + std::to_string(port_) +
                     ". Check the IP, the port and that the host has created the room.");
            link_ = Link::Disconnected;
            running_ = false;
            return;
        }
        hasSocket_ = true;
        socket_.setBlocking(true);
        sf::Packet hello;
        hello << static_cast<std::uint8_t>(net::MsgType::Hello) << roomCode_;
        socket_.send(hello);
        socket_.setBlocking(false);
    }

    lastReceived_.restart();
    pingClock_.restart();

    while (running_)
    {
        // 1. Send queued packets. Blocking send keeps whole packets intact.
        for (;;)
        {
            sf::Packet out;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (outbox_.empty()) break;
                out = std::move(outbox_.front());
                outbox_.pop_front();
            }
            if (!hasSocket_) continue;
            socket_.setBlocking(true);
            Status st = socket_.send(out);
            socket_.setBlocking(false);
            if (st != Status::Done) break;
        }

        // 2. Keep-alive ping.
        if (hasSocket_ && pingClock_.getElapsedTime().asMilliseconds() >= net::PING_INTERVAL_MS)
        {
            pingClock_.restart();
            pingSent_.restart();
            sf::Packet ping;
            ping << static_cast<std::uint8_t>(net::MsgType::Ping);
            socket_.setBlocking(true);
            socket_.send(ping);
            socket_.setBlocking(false);
        }

        // 3. Timeout.
        if (hasSocket_ && lastReceived_.getElapsedTime().asMilliseconds() > net::TIMEOUT_MS)
        {
            setError("Connection timed out: no data from the other player for 5 seconds.");
            socket_.disconnect();
            hasSocket_ = false;
            otherConnected_ = false;
            if (role_ == Role::Client) { link_ = Link::Disconnected; running_ = false; }
            else link_ = Link::Listening;
            continue;
        }

        // 4. Wait for the listener or the connected socket.
        sf::SocketSelector selector;
        if (role_ == Role::Host) selector.add(listener_);
        if (hasSocket_) selector.add(socket_);
        if (!selector.wait(sf::milliseconds(10))) continue;

        // Host: a new connection. The first one (with the right code) becomes the client;
        // any other connection while the room is full is refused.
        if (role_ == Role::Host && selector.isReady(listener_))
        {
            if (hasSocket_)
            {
                sf::TcpSocket extra;
                if (listener_.accept(extra) == Status::Done)
                {
                    // Read the client's Hello first. Closing with unread data would reset the
                    // connection, and the client could miss the reason.
                    extra.setBlocking(true);
                    sf::SocketSelector waitHello;
                    waitHello.add(extra);
                    sf::Packet ignored;
                    if (waitHello.wait(sf::milliseconds(500)) && waitHello.isReady(extra)) extra.receive(ignored);
                    sf::Packet reject;
                    reject << static_cast<std::uint8_t>(net::MsgType::Reject)
                           << std::string("The room is full (2 players).");
                    extra.send(reject);
                    extra.disconnect();
                }
                continue;
            }

            if (listener_.accept(socket_) != Status::Done) continue;
            socket_.setBlocking(true);
            sf::SocketSelector wait;
            wait.add(socket_);
            sf::Packet first;
            bool gotHello = wait.wait(sf::seconds(3)) && wait.isReady(socket_) &&
                            socket_.receive(first) == Status::Done;
            std::uint8_t type = 0;
            std::string code;
            bool isHello = gotHello && (first >> type) && type == static_cast<std::uint8_t>(net::MsgType::Hello) &&
                           (first >> code);
            if (!isHello || code != roomCode_)
            {
                sf::Packet reject;
                reject << static_cast<std::uint8_t>(net::MsgType::Reject)
                       << std::string(isHello ? "Wrong room code." : "No valid join request.");
                socket_.send(reject);
                socket_.disconnect();
                socket_.setBlocking(false);
                continue;
            }
            hasSocket_ = true;
            otherConnected_ = true;
            link_ = Link::Connected;
            lastReceived_.restart();
            sf::Packet welcome;
            welcome << static_cast<std::uint8_t>(net::MsgType::Welcome) << static_cast<std::uint8_t>(1);
            socket_.send(welcome);
            socket_.setBlocking(false);
            continue;
        }

        if (hasSocket_ && selector.isReady(socket_))
        {
            sf::Packet in;
            Status st = socket_.receive(in);
            if (st == Status::Done)
            {
                lastReceived_.restart();
                // Read the type from a copy, so the packet forwarded to the game is unchanged.
                sf::Packet view = in;
                std::uint8_t type = 0;
                if (!(view >> type)) continue;
                switch (static_cast<net::MsgType>(type))
                {
                case net::MsgType::Ping:
                {
                    sf::Packet pong;
                    pong << static_cast<std::uint8_t>(net::MsgType::Pong);
                    socket_.setBlocking(true);
                    socket_.send(pong);
                    socket_.setBlocking(false);
                    break;
                }
                case net::MsgType::Pong:
                    latencyMs_ = static_cast<int>(pingSent_.getElapsedTime().asMilliseconds());
                    break;
                case net::MsgType::Welcome:
                {
                    std::uint8_t index = 0;
                    view >> index;
                    playerIndex_ = index;
                    otherConnected_ = true;
                    link_ = Link::Connected;
                    break;
                }
                case net::MsgType::Reject:
                {
                    std::string reason;
                    view >> reason;
                    setError(reason);
                    socket_.disconnect();
                    hasSocket_ = false;
                    link_ = Link::Disconnected;
                    running_ = false;
                    break;
                }
                case net::MsgType::Leave:
                    st = Status::Disconnected;
                    break;
                default:
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    inbox_.push_back(std::move(in));
                    break;
                }
                }
            }
            if (st == Status::Disconnected || st == Status::Error)
            {
                socket_.disconnect();
                hasSocket_ = false;
                otherConnected_ = false;
                if (role_ == Role::Client)
                {
                    if (lastError().empty()) setError("The host closed the room or the connection was lost.");
                    link_ = Link::Disconnected;
                    running_ = false;
                }
                else
                {
                    link_ = Link::Listening;   // the room stays open for another player
                }
            }
        }
    }
}
