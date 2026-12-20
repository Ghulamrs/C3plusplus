#include <cstdio>
#include <map>
#include <string>
#include <vector>
struct Inner { std::string name; };
struct Entry { std::string label; const char *raw; Inner in; std::string arr[2]; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        std::map<std::string, int> at;
        std::map<std::string, std::string> names;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.label] = k;
            at[e.in.name] = k + 10;
            at[e.arr[1]] = k + 20;
            at[s[k].label] += 100;
            names[e.label] = e.in.name;
            names[e.in.name] = "fixed";
        }
        for (std::map<std::string, int>::iterator it = at.begin(); it != at.end(); ++it) total = total * 5 + it->first.size() * 1000 + it->second;
        for (std::map<std::string, std::string>::iterator it = names.begin(); it != names.end(); ++it) total = total * 5 + it->first.size() + it->second.size() * 10;
        total += f(1);
    }
    template <class Fn> void conv(const std::vector<E> &s, Fn f) {
        std::map<std::string, int> at;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.raw] = k;
        }
        for (std::map<std::string, int>::iterator it = at.begin(); it != at.end(); ++it) total = total * 5 + it->first.size() * 1000 + it->second;
        total += f(1);
    }
    template <class Fn> void temp(const std::vector<E> &s, Fn f) {
        std::map<std::string, int> at;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.label + "x"] = k;
        }
        for (std::map<std::string, int>::iterator it = at.begin(); it != at.end(); ++it) total = total * 5 + it->first.size() * 1000 + it->second;
        total += f(1);
    }
};
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    v[0].label = "a"; v[1].label = "bb"; v[2].label = "a";
    v[0].raw = "r"; v[1].raw = "rr"; v[2].raw = "r";
    v[0].in.name = "nnn"; v[1].in.name = "n"; v[2].in.name = "nn";
    v[0].arr[1] = "wxyz"; v[1].arr[1] = "wxyz"; v[2].arr[1] = "wxyzv";
    Flow<Entry> fl;
    fl.build(v, One()); std::printf("%lld\n", fl.total);
    fl.conv(v, One()); std::printf("%lld\n", fl.total);
    fl.temp(v, One()); std::printf("%lld\n", fl.total);
    return 0;
}
