#include "device.hpp"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

int main() {
    using namespace ow;
    Device d;
    d.id = "abc";
    d.name = "Computer Lab PC 01";
    d.workspace = "School";

    CHECK(d.status() == Status::Offline);
    d.connected = true;
    CHECK(d.status() == Status::Online);

    d.changes.push_back({"c1", "Hardware", "RAM", "16 GB", "8 GB", "t"});
    CHECK(d.status() == Status::Changed);
    d.connected = false;
    CHECK(d.status() == Status::Changed);  // stays red while disconnected

    CHECK(!d.acknowledge("nope"));
    CHECK(d.acknowledge("c1"));
    CHECK(!d.acknowledge("c1"));
    CHECK(d.status() == Status::Offline);
    CHECK(d.changes.size() == 1);  // history is kept

    Filter f;
    CHECK(f.matches(d));
    f.query = "lab pc";
    CHECK(f.matches(d));
    f.workspace = "Home";
    CHECK(!f.matches(d));
    f.workspace = "School";
    f.status = static_cast<int>(Status::Online);
    CHECK(!f.matches(d));

    std::cout << "domain tests passed\n";
}
