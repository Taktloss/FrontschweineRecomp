/* The room of an online game, host and guests in one program over 127.0.0.1. */
#include <chrono>
#include <thread>

#include "../hm_room.h"
#include "check.h"

using namespace hm;

static uint64_t now = 1000;

template <class F> static bool until(F done, std::initializer_list<Room *> rooms, int beats = 600) {
    for (int i = 0; i < beats; i++) {
        for (Room *r : rooms) r->tick(now);
        if (done()) return true;
        now += 20;
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }
    return false;
}

int main() {
    std::string name;
    int port = 0;
    CHECK(split_address(" 10.0.0.2 ", &name, &port) && name == "10.0.0.2" && port == kNetPort);
    CHECK(split_address("host.example:8000", &name, &port) && name == "host.example" && port == 8000);
    CHECK(!split_address("", &name, &port) && !split_address("a:0", &name, &port) && !split_address("a:b:1", &name, &port));

    const int at = 47801;
    const std::string there = "127.0.0.1:" + std::to_string(at);
    Room host, a, b, c, d, old;
    CHECK(host.host(at, "1", "h"));
    CHECK(!d.host(at, "1", "d") && d.fail() == Room::Fail::Port);
    CHECK(!host.start());

    CHECK(old.join(there, "0", "old"));
    CHECK(until([&] { return old.state() == Room::State::Off; }, {&host, &old}));
    CHECK(old.fail() == Room::Fail::Version);

    CHECK(a.join(there, "1", "a"));
    CHECK(until([&] { return a.state() == Room::State::Joined; }, {&host, &a}));
    CHECK(b.join(there, "1", "b"));
    CHECK(until([&] { return b.state() == Room::State::Joined && a.members().size() == 3; }, {&host, &a, &b}));
    CHECK(a.self() == 1 && b.self() == 2);
    CHECK(host.owner(0) == 0 && host.owner(1) == 1 && host.owner(2) == 2 && host.owner(3) == 0);
    host.turn_owner(3, 1);
    CHECK(until([&] { return a.owner(3) == 1; }, {&host, &a, &b}));

    CHECK(c.join(there, "1", "c") && d.join(there, "1", "d"));
    CHECK(until([&] { return d.state() == Room::State::Off; }, {&host, &a, &b, &c, &d}));
    CHECK(d.fail() == Room::Fail::Full);
    c.leave();
    a.leave();                          /* the ones behind move up, a chosen player goes back to the round */
    CHECK(until([&] { return b.self() == 1 && b.members().size() == 2; }, {&host, &b}));
    CHECK(host.owner(3) == 1 && host.owner(2) == 0);

    CHECK(host.start());
    CHECK(until([&] { return host.state() == Room::State::Go && b.state() == Room::State::Go; }, {&host, &b}));
    CHECK(host.result().seats == 2 && b.result().seats == 2 && b.result().seat == 1);
    CHECK(host.result().session == b.result().session && host.result().delay == b.result().delay);
    CHECK(b.result().peer == there && host.result().bind == "0.0.0.0:" + std::to_string(at));
    for (int i = 0; i < 4; i++) CHECK(host.result().owner[i] == b.result().owner[i]);

    CHECK(d.join("127.0.0.1:1", "1", "d"));
    CHECK(until([&] { return d.state() == Room::State::Off; }, {&d}));
    CHECK(d.fail() == Room::Fail::NoAnswer);
    std::puts("test_room ok");
    return 0;
}
