#include <cstdio>
#include <map>
struct ByKey {
    static int key(int r) { return -r; }
    bool operator()(int a, int b) const { return key(a) < key(b); }
};
int main() {
    std::map<int, int, ByKey> m;
    for (int i = 0; i < 5; i++) m[i] = i * i;
    int s = 0, first = m.begin()->first;
    for (std::map<int, int, ByKey>::iterator i = m.begin(); i != m.end(); ++i) s += i->second;
    std::printf("%d %d %d\n", static_cast<int>(m.size()), first, s);
}
