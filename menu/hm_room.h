/* The room of an online game: the host waits, the others join with its address, the host says who plays whom and
 * starts for all. UDP on the port the game itself uses afterwards, so one forwarded port is enough. No SDL, no game:
 * the caller calls tick() with a clock. */
#ifndef HM_ROOM_H
#define HM_ROOM_H

#include <cstdint>
#include <string>
#include <vector>

namespace hm {

constexpr int kSeats = 4;               /* the host and up to three guests */
constexpr int kNetPort = 7777;

struct NetStart {
    int seat = 0, seats = 0, delay = 2;
    uint32_t session = 0;
    int owner[4] = {0, 0, 0, 0};        /* game player (from 0) -> seat */
    std::string bind, peer;             /* "address:port" for the session */
};

class Room {
public:
    enum class State { Off, Hosting, Joining, Joined, Starting, Go };
    enum class Fail { None, Port, Address, NoAnswer, Version, Full, Lost, Closed };

    ~Room() { leave(); }
    bool host(int port, const std::string &version, const std::string &name);
    bool join(const std::string &address, const std::string &version, const std::string &name);
    void leave();                               /* tells the others */
    bool tick(uint64_t now_ms);                 /* true: something to show has changed */
    bool start();                               /* host with at least one guest */

    State state() const { return state_; }
    Fail fail() const { return fail_; }
    bool hosting() const { return host_; }
    int self() const { return self_; }
    int port() const { return port_; }
    const std::vector<std::string> &members() const { return names_; }    /* by seat, the host first */
    int owner(int player) const { return owner_[player]; }
    void turn_owner(int player, int dir);       /* host: the next participant takes this player */
    const NetStart &result() const { return start_; }    /* when state() is Go */

private:
    struct Peer { uint64_t addr = 0, heard = 0; int rtt = 0; std::string name; bool ready = false; };
    bool open(int port);
    void close();
    void send(uint64_t addr, const std::string &);
    void handle(uint64_t addr, const std::vector<std::string> &, uint64_t now);
    void share_owners();
    void drop(size_t peer);
    void failed(Fail);
    std::string room_message(size_t peer) const;

    intptr_t socket_ = -1;
    State state_ = State::Off;
    Fail fail_ = Fail::None;
    bool host_ = false, changed_ = false;
    int self_ = 0, port_ = kNetPort;
    std::string version_, name_;
    std::vector<std::string> names_;
    std::vector<Peer> peers_;                   /* host: the guests, seat = index + 1 */
    uint64_t server_ = 0, next_ = 0, since_ = 0, heard_ = 0, now_ = 0;
    int owner_[4] = {0, 0, 0, 0};
    bool chosen_[4] = {};
    NetStart start_;
};

/* "name or address[:port]" */
bool split_address(const std::string &text, std::string *host, int *port);
/* The IPv4 addresses of this computer that others may reach. */
std::vector<std::string> own_addresses();

}
#endif
