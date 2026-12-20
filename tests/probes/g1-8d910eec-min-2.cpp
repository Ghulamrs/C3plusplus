#include <cstdio>
#include <string>
struct Effects { int reads; std::string note; };
template <class E> struct Flow {
    Effects arr[4];
    template <class Fn> void build(const E &e, Fn effectsOf) {
        arr[1] = effectsOf(e.v);
    }
};
struct Entry { int v; };
struct Weigh { Effects operator()(int v) const { Effects f = { v, "n" }; return f; } };
int main() {
    Entry e = { 5 };
    Flow<Entry> fl;
    fl.build(e, Weigh());
    std::printf("%d %s\n", fl.arr[1].reads, fl.arr[1].note.c_str());
    return 0;
}
