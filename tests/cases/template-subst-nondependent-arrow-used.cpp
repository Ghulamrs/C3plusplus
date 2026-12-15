#include <cstdio>
#include <map>
#include <string>
struct Box {
    int k;
    operator int() const { return k * 2; }
};
struct Ptr {
    Box *b;
    Box *operator->() const { return b; }
};
template <class T> struct G {
    std::map<int, std::string> names;
    T fill;
    std::size_t n() const {
        std::size_t t = 0;
        for (std::map<int, std::string>::const_iterator i = names.begin(); i != names.end(); ++i) t += i->second.size() + i->first;
        return t;
    }
    int via() const { Box x; x.k = 5; Ptr p; p.b = &x; int w = x; return p->k + w; }
};
int main() {
    G<int> g;
    g.fill = 0;
    g.names[1] = "one";
    g.names[2] = "three";
    std::printf("%zu %d\n", g.n(), g.via());
}
