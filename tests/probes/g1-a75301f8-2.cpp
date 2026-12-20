#include <array>
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
struct Entry { std::string label; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void ops(const std::vector<E> &s, Fn f) {
        std::map<int, int> at;
        std::map<int, int> &ref = at;
        std::vector<int> vec(4);
        std::map<int, long long> um;
        std::array<int, 4> arr;
        std::vector<bool> bits(4);
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            at[k] = k;
            at[k] += 2;
            at[k]++;
            ++at[k];
            at[k] <<= 1;
            ref[k + 10] = at[k] + 1;
            at[k + 20] = ref[k + 30] = 5;
            (at[k + 40]) = f(k);
            vec[k] = k * 3;
            vec[k] -= 1;
            um[k] = k * 100000LL;
            um[k] *= 3;
            arr[k] = k + 7;
            bits[k] = k % 2 == 0;
            at[k] = at[k] > 5 ? at[k] : -at[k];
        }
        for (std::map<int, int>::iterator it = at.begin(); it != at.end(); ++it) total = total * 3 + it->first + it->second;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) total += vec[k] + um[k] + arr[k] + bits[k];
    }
};
struct One { int operator()(int x) const { return x + 1; } };
int main() {
    std::vector<Entry> v(3);
    Flow<Entry> fl;
    fl.ops(v, One());
    std::printf("%lld\n", fl.total);
    return 0;
}
