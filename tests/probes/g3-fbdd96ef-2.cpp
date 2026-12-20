#include <cstdio>
#include <unordered_map>
#include <unordered_set>
#include <string>
int main() {
    std::unordered_map<std::string, long long> m;
    m["a"] = 1; m["bb"] = 20; m["ccc"] = 300;
    std::unordered_map<std::string, long long>::iterator i = m.find("bb");
    m.erase(i);
    std::unordered_map<char, double> c;
    c['x'] = 1.5; c['y'] = 2.5;
    std::unordered_map<char, double>::iterator ci = c.find('x');
    c.erase(ci);
    std::unordered_set<long long> s;
    s.insert(5); s.insert(6); s.insert(7);
    std::unordered_set<long long>::iterator si = s.find(6);
    s.erase(si);
    long long t = 0;
    for (std::unordered_set<long long>::iterator k = s.begin(); k != s.end(); ++k) t += *k;
    std::printf("%d %lld %d %g %d %lld\n", (int)m.size(), m["a"] + m["ccc"], (int)c.size(), c['y'], (int)s.size(), t);
    return 0;
}
