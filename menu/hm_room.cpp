#include "hm_room.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

/* Messages are one datagram each, fields separated by tabs, the first names the protocol.
 *   guest: JOIN version name rtt        host: ROOM seat owner0..3 name0 [name1..]     NO reason
 *   host:  PING stamp                   guest: PONG stamp
 *   host:  GO seat seats delay session owner0..3      guest: OK
 *   both:  BYE */

namespace hm {
namespace {

constexpr const char *kMagic = "FSRAUM1";
constexpr uint64_t kBeat = 300, kSilent = 5000, kAnswer = 8000, kStartWait = 5000, kLinger = 400;

uint64_t pack(const sockaddr_in &a) { return (uint64_t)ntohl(a.sin_addr.s_addr) << 16 | ntohs(a.sin_port); }
sockaddr_in unpack(uint64_t v) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl((uint32_t)(v >> 16));
    a.sin_port = htons((uint16_t)v);
    return a;
}

std::string clean(std::string s) {
    for (char &c : s)
        if ((unsigned char)c < 32) c = ' ';
    if (s.size() > 24) s.resize(24);
    while (!s.empty() && ((unsigned char)s.back() & 0x80)) s.pop_back();    /* never half a letter */
    return s;
}

std::vector<std::string> split(const char *data, size_t n) {
    std::vector<std::string> out(1);
    for (size_t i = 0; i < n; i++) {
        if (data[i] == '\t') out.emplace_back();
        else out.back() += data[i];
    }
    return out;
}

int number(const std::vector<std::string> &f, size_t i, int low, int high) {
    const long v = i < f.size() ? std::strtol(f[i].c_str(), nullptr, 10) : low;
    return (int)(v < low ? low : v > high ? high : v);
}

std::string dotted(uint64_t v) {
    const uint32_t ip = (uint32_t)(v >> 16);
    return std::to_string(ip >> 24) + "." + std::to_string(ip >> 16 & 255) + "." + std::to_string(ip >> 8 & 255) + "." +
           std::to_string(ip & 255);
}

}

bool split_address(const std::string &text, std::string *host, int *port) {
    std::string t;
    for (char c : text)
        if ((unsigned char)c > 32) t += c;
    *port = kNetPort;
    const size_t colon = t.rfind(':');
    if (colon != std::string::npos) {
        const std::string p = t.substr(colon + 1);
        if (p.empty() || p.size() > 5 || p.find_first_not_of("0123456789") != p.npos) return false;
        *port = std::atoi(p.c_str());
        if (*port < 1 || *port > 65535) return false;
        t.resize(colon);
    }
    *host = t;
    return !t.empty() && t.find(':') == t.npos;
}

std::vector<std::string> own_addresses() {
    std::vector<std::string> out;
#ifndef _WIN32
    ifaddrs *all = nullptr;
    if (getifaddrs(&all) != 0) return out;
    for (ifaddrs *i = all; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || (i->ifa_flags & IFF_LOOPBACK) || !(i->ifa_flags & IFF_UP))
            continue;
        const std::string name = i->ifa_name ? i->ifa_name : "";
        bool virtual_net = false;
        for (const char *p : {"docker", "virbr", "veth", "br-", "podman", "waydroid", "lxc"}) virtual_net |= name.rfind(p, 0) == 0;
        if (!virtual_net) out.push_back(dotted(pack(*(const sockaddr_in *)i->ifa_addr)));
    }
    freeifaddrs(all);
#endif
    return out;
}

bool Room::open(int port) {
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
#endif
    socket_ = (intptr_t)socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_ < 0) return false;
#ifdef _WIN32
    u_long on = 1;
    ioctlsocket(socket_, FIONBIO, &on);
#else
    fcntl((int)socket_, F_SETFL, O_NONBLOCK);
    fcntl((int)socket_, F_SETFD, FD_CLOEXEC);
#endif
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    if (bind(socket_, (const sockaddr *)&a, sizeof a) != 0) {
        close();
        return false;
    }
    return true;
}

void Room::close() {
    if (socket_ < 0) return;
#ifdef _WIN32
    closesocket(socket_);
#else
    ::close((int)socket_);
#endif
    socket_ = -1;
}

void Room::send(uint64_t addr, const std::string &rest) {
    if (socket_ < 0) return;
    const std::string m = std::string(kMagic) + "\t" + rest;
    const sockaddr_in a = unpack(addr);
    sendto(socket_, m.data(), (int)m.size(), 0, (const sockaddr *)&a, sizeof a);
}

bool Room::host(int port, const std::string &version, const std::string &name) {
    leave();
    fail_ = Fail::None;
    if (!open(port)) {
        fail_ = Fail::Port;
        return false;
    }
    host_ = true;
    port_ = port;
    version_ = version;
    name_ = clean(name);
    self_ = 0;
    names_ = {name_};
    for (bool &c : chosen_) c = false;
    share_owners();
    state_ = State::Hosting;
    return true;
}

bool Room::join(const std::string &address, const std::string &version, const std::string &name) {
    leave();
    fail_ = Fail::None;
    std::string host;
    int port;
    addrinfo hints{}, *found = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (!split_address(address, &host, &port) || !open(0) || getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found) {
        close();
        fail_ = Fail::Address;
        return false;
    }
    sockaddr_in a = *(const sockaddr_in *)found->ai_addr;
    freeaddrinfo(found);
    a.sin_port = htons((uint16_t)port);
    server_ = pack(a);
    host_ = false;
    port_ = port;
    version_ = version;
    name_ = clean(name);
    names_.clear();
    next_ = since_ = heard_ = 0;
    state_ = State::Joining;
    return true;
}

void Room::leave() {
    if (state_ != State::Off && state_ != State::Go) {
        if (host_)
            for (const Peer &p : peers_) send(p.addr, "BYE");
        else send(server_, "BYE");
    }
    close();
    peers_.clear();
    names_.clear();
    state_ = State::Off;
}

void Room::failed(Fail why) {
    leave();
    fail_ = why;
    changed_ = true;
}

/* Players nobody was chosen for go round: 1 and 3 to the host, 2 and 4 to the guest. */
void Room::share_owners() {
    const int n = (int)names_.size();
    for (int i = 0; i < 4; i++) {
        if (chosen_[i] && owner_[i] < n) continue;
        chosen_[i] = false;
        owner_[i] = n ? i % n : 0;
    }
}

void Room::turn_owner(int player, int dir) {
    const int n = (int)names_.size();
    if (!host_ || state_ != State::Hosting || player < 0 || player > 3 || n < 1) return;
    owner_[player] = (owner_[player] + (dir < 0 ? n - 1 : 1)) % n;
    chosen_[player] = true;
    next_ = 0;
}

void Room::drop(size_t i) {
    peers_.erase(peers_.begin() + i);
    names_.erase(names_.begin() + i + 1);
    for (int p = 0; p < 4; p++) {       /* the seats behind move up */
        if (owner_[p] == (int)i + 1) chosen_[p] = false;
        else if (owner_[p] > (int)i + 1) owner_[p]--;
    }
    share_owners();
    changed_ = true;
}

std::string Room::room_message(size_t i) const {
    std::string m = "ROOM\t" + std::to_string(i + 1);
    for (int o : owner_) m += "\t" + std::to_string(o);
    for (const std::string &n : names_) m += "\t" + n;
    return m;
}

bool Room::start() {
    if (!host_ || state_ != State::Hosting || peers_.empty()) return false;
    /* Half of the two longest ways, in pictures of 20 ms, and two to spare. */
    int worst = 0, second = 0;
    for (Peer &p : peers_) {
        p.ready = false;
        if (p.rtt > worst) second = worst, worst = p.rtt;
        else if (p.rtt > second) second = p.rtt;
    }
    start_ = NetStart{};
    start_.seat = 0;
    start_.seats = (int)names_.size();
    start_.delay = std::clamp((worst + second + 39) / 40 + 2, 3, 20);
    start_.session = (uint32_t)(now_ * 2654435761u) | 1u;
    for (int i = 0; i < 4; i++) start_.owner[i] = owner_[i];
    start_.bind = "0.0.0.0:" + std::to_string(port_);
    state_ = State::Starting;
    since_ = now_;
    next_ = 0;
    return true;
}

void Room::handle(uint64_t addr, const std::vector<std::string> &f, uint64_t now) {
    if (f.size() < 2 || f[0] != kMagic) return;
    const std::string &what = f[1];
    if (host_) {
        auto p = std::find_if(peers_.begin(), peers_.end(), [&](const Peer &q) { return q.addr == addr; });
        if (what == "JOIN" && f.size() >= 4) {
            if (state_ != State::Hosting) return;
            if (f[2] != version_) return send(addr, "NO\tversion");
            if (p == peers_.end()) {
                if ((int)names_.size() >= kSeats) return send(addr, "NO\tfull");
                peers_.push_back({addr, now, 0, clean(f[3]), false});
                names_.push_back(peers_.back().name);
                share_owners();
                changed_ = true;
                next_ = 0;
                return;
            }
            p->heard = now;
        }
        if (p == peers_.end()) return;
        if (what == "PONG" && f.size() >= 3) {
            const uint64_t then = std::strtoull(f[2].c_str(), nullptr, 10);
            if (then <= now && now - then < 4000) p->rtt = (int)(now - then);
            p->heard = now;
        } else if (what == "OK") {
            p->ready = true;
            p->heard = now;
        } else if (what == "BYE") {
            drop((size_t)(p - peers_.begin()));
            if (state_ == State::Starting) state_ = State::Hosting;
        }
        return;
    }
    if (addr != server_) return;
    heard_ = now;
    if (what == "ROOM" && f.size() >= 7 && (state_ == State::Joining || state_ == State::Joined)) {
        std::vector<std::string> names(f.begin() + 7, f.end());
        if (names.size() > (size_t)kSeats) return;
        const int self = number(f, 2, 1, kSeats - 1);
        int owner[4];
        for (int i = 0; i < 4; i++) owner[i] = number(f, 3 + i, 0, kSeats - 1);
        if (state_ != State::Joined || self != self_ || names != names_ || !std::equal(owner, owner + 4, owner_))
            changed_ = true;
        state_ = State::Joined;
        self_ = self;
        names_ = names;
        std::copy(owner, owner + 4, owner_);
    } else if (what == "PING" && f.size() >= 3) {
        send(server_, "PONG\t" + f[2]);
    } else if (what == "GO" && f.size() >= 10 && (state_ == State::Joined || state_ == State::Starting)) {
        if (state_ == State::Joined) {
            start_ = NetStart{};
            start_.seat = number(f, 2, 1, kSeats - 1);
            start_.seats = number(f, 3, 2, kSeats);
            start_.delay = number(f, 4, 2, 20);
            start_.session = (uint32_t)std::strtoul(f[5].c_str(), nullptr, 10);
            for (int i = 0; i < 4; i++) start_.owner[i] = number(f, 6 + i, 0, kSeats - 1);
            start_.bind = "0.0.0.0:0";
            start_.peer = dotted(server_) + ":" + std::to_string(port_);
            state_ = State::Starting;
            since_ = now;
            changed_ = true;
        }
        send(server_, "OK");
    } else if (what == "NO" && f.size() >= 3) {
        failed(f[2] == "version" ? Fail::Version : Fail::Full);
    } else if (what == "BYE" && state_ != State::Starting) {
        failed(Fail::Closed);
    }
}

bool Room::tick(uint64_t now) {
    changed_ = false;
    now_ = now;
    if (state_ == State::Off || state_ == State::Go) return false;
    for (int n = 0; n < 64 && socket_ >= 0; n++) {
        char data[512];
        sockaddr_in from{};
        socklen_t len = sizeof from;
        const int got = (int)recvfrom(socket_, data, sizeof data, 0, (sockaddr *)&from, &len);
        if (got < 0) break;
        handle(pack(from), split(data, (size_t)got), now);
    }
    if (state_ == State::Off) return changed_;

    if (host_) {
        for (size_t i = peers_.size(); i-- > 0;)
            if (now - peers_[i].heard > kSilent) {
                drop(i);
                if (state_ == State::Starting) state_ = State::Hosting;
            }
        if (now >= next_) {
            next_ = now + (state_ == State::Starting ? 100 : kBeat);
            for (size_t i = 0; i < peers_.size(); i++) {
                if (state_ == State::Hosting) {
                    send(peers_[i].addr, room_message(i));
                    send(peers_[i].addr, "PING\t" + std::to_string(now));
                } else {
                    std::string m = "GO\t" + std::to_string(i + 1) + "\t" + std::to_string(start_.seats) + "\t" +
                                    std::to_string(start_.delay) + "\t" + std::to_string(start_.session);
                    for (int o : start_.owner) m += "\t" + std::to_string(o);
                    send(peers_[i].addr, m);
                }
            }
        }
        if (state_ == State::Starting) {
            if (std::all_of(peers_.begin(), peers_.end(), [](const Peer &p) { return p.ready; })) {
                close();
                state_ = State::Go;
                changed_ = true;
            } else if (now - since_ > kStartWait) {
                state_ = State::Hosting;
                changed_ = true;
            }
        }
        return changed_;
    }

    if (state_ == State::Starting) {
        if (now - since_ > kLinger) {           /* long enough to answer a repeated GO */
            close();
            state_ = State::Go;
            changed_ = true;
        }
        return changed_;
    }
    if (!since_) since_ = heard_ = now;
    if (state_ == State::Joining && now - since_ > kAnswer) failed(Fail::NoAnswer);
    else if (state_ == State::Joined && now - heard_ > kSilent) failed(Fail::Lost);
    else if (now >= next_) {
        next_ = now + kBeat;
        send(server_, "JOIN\t" + version_ + "\t" + name_);
    }
    return changed_;
}

}
