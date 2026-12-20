#include <cstdio>
#include <map>
#include <string>
#include <vector>
struct Entry { std::string label; };
static int g = 5;
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void conv(const std::vector<E> &s, Fn f) {
        std::map<int, int> at;
        std::map<int, double> dbl;
        std::map<int, char> chr;
        std::map<int, bool> flag;
        std::map<int, long long> wide;
        std::map<int, unsigned> uns;
        std::map<int, int *> ptr;
        std::map<int, unsigned char> byte;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            at[k] = 2.7;
            dbl[k] = k;
            chr[k] = 300 + k;
            flag[k] = 5;
            wide[k] = -1;
            uns[k] = -1;
            ptr[k] = 0;
            byte[k] = -1;
        }
        ptr[1] = &g;
        wide[2] = 1LL << 40;
        dbl[0] = 'a';
        for (int k = 0; k < static_cast<int>(s.size()); ++k)
            total += at[k] + static_cast<long long>(dbl[k] * 2) + chr[k] + flag[k] + wide[k] + (uns[k] >> 28) + (ptr[k] != 0) + byte[k];
        total += f(1);
    }
};
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    Flow<Entry> fl;
    fl.conv(v, One());
    std::printf("%lld\n", fl.total);
    return 0;
}
