#include <stdio.h>
#include <map>
#include <string>

struct Seen { int count = 3; bool used = false; };
struct Named { std::string name = "n"; int at = 7; };

template <class V> int read(const V &v) { return v.count; }
template <class V> int fresh() { return read(V()); }
template <class V> V made() { return V(); }
template <class V> int held() { V v = V(); return v.count * 2; }
template <class V> int bound() { const V &r = V(); return r.count + r.used; }

int main() {
    std::map<int, Seen> seen;
    seen[1].used = true;
    seen[2];
    printf("%d %d %d %d\n", seen[1].count, seen[1].used, seen[2].count, seen[2].used);
    std::map<int, Named> names;
    names[4].at = 9;
    printf("%s %d %s %d\n", names[4].name.c_str(), names[4].at, names[5].name.c_str(), names[5].at);
    Seen s = made<Seen>();
    printf("%d %d %d %d %d\n", fresh<Seen>(), held<Seen>(), s.count, s.used, bound<Seen>());
    return 0;
}
