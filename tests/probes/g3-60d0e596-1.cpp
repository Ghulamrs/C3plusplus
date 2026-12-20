#include <cstdio>
#include <map>
#include <set>
#include <string>
int main() {
    std::map<std::string, double> m;
    const char *n[] = { "a", "b", "c", "d", "e", "f" };
    for (int i = 0; i < 6; i++) m[n[i]] = i * 1.5;
    std::map<std::string, double>::iterator r = m.erase(m.find("b"), m.find("e"));
    std::set<long long> s;
    for (long long i = 0; i < 10; i++) s.insert(i * i);
    std::set<long long>::iterator a = s.find(4), b = s.find(49);
    s.erase(a, b);
    long long t = 0;
    for (std::set<long long>::iterator i = s.begin(); i != s.end(); ++i) t = t * 3 + *i;
    std::map<char, char> e;
    e['q'] = 'r';
    e.erase(e.begin(), e.end());
    std::printf("%d %s %g %d %lld %d\n", (int)m.size(), r->first.c_str(), r->second, (int)s.size(), t, (int)e.size());
    return 0;
}
