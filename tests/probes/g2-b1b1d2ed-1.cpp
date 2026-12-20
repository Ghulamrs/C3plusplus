#include <cstdio>
#include <vector>
#include <string>
#include <map>
static int constCalls, mutCalls;
struct Tab {
    int d[4];
    int &operator[](int i) { mutCalls++; return d[i]; }
    const int &operator[](int i) const { constCalls++; return d[i]; }
    int size() const { constCalls += 10; return 4; }
    int size() { mutCalls += 10; return 4; }
    int at(int i, int scale = 2) const { return d[i] * scale; }
    static int cap() { return 99; }
};
template <class E> struct Flow {
    Tab tab;
    mutable Tab mtab;
    std::string name;
    std::map<int, int> m;
    std::vector<E> items;
};
template <class E> int rd(const Flow<E> &f) {
    int n = 0;
    for (int k = 0; k < f.tab.size(); ++k) n += f.tab[k] + f.mtab[k];
    n += f.name[1] + (int)f.name.size() + f.tab.at(1) + f.tab.at(1, 5) + f.tab.cap();
    n += (int)f.items.size() + (int)f.m.size();
    return n;
}
template <class E> int wr(Flow<E> &f) {
    for (int k = 0; k < f.tab.size(); ++k) f.tab[k] += k;
    f.name[0] = 'z';
    f.m[7] = 3;
    f.m[2] += 5;
    f.items[1] = f.items[0];
    return f.tab[3] + f.m[7] + (int)f.m.size();
}
int main() {
    Flow<long> f;
    for (int i = 0; i < 4; i++) { f.tab.d[i] = i * 10; f.mtab.d[i] = 1; }
    f.name = "abc"; f.items.push_back(5); f.items.push_back(6);
    int a = rd(f);
    std::printf("%d c%d m%d\n", a, constCalls, mutCalls);
    int b = wr(f);
    std::printf("%d c%d m%d %s %ld\n", b, constCalls, mutCalls, f.name.c_str(), f.items[1]);
    Flow<char> g; g.name = "qq"; g.tab = f.tab; g.mtab = f.tab;
    std::printf("%d\n", rd(g));
    return 0;
}
