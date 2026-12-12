// A member's own braced initialiser on a class with an initializer_list constructor, in the implicit constructor and in a
// written one that leaves the member out: the list's elements braced, written objects, or both.
#include <cstdio>
#include <string>
#include <vector>

struct Braced { std::vector<std::vector<int> > s{ { 1, 2 } }; };
struct Written { std::vector<std::string> s{ std::string("ab"), std::string("c") }; };
struct Moved { std::vector<std::vector<int> > s{ std::vector<int>(), std::vector<int>(3, 5) }; };
struct Left {
    std::vector<std::string> s{ std::string("x"), std::string("yz") };
    int k;
    Left() : k(3) {}
};

int main() {
    Braced b;
    Written w;
    Moved m;
    Left l;
    std::printf("%d %d %s %d %d | %d %s %d\n", (int)b.s[0].size(), b.s[0][1], w.s[0].c_str(), (int)m.s.size(), m.s[1][2],
                (int)l.s.size(), l.s[1].c_str(), l.k);
    return 0;
}
