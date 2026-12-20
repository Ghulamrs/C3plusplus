#include <cstdio>
#include <string>

struct Other { int v; };
struct Control {
    std::string target;
    Control &operator=(const Other &o) { target = "other"; return *this; }
};

int main() {
    Control d, e, c;
    c.target = "abc";
    d = c;
    e = d;
    std::printf("%s %s\n", d.target.c_str(), e.target.c_str());
    return 0;
}
