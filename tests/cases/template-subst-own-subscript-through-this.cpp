// `(*this)[i]` - a class template's own operator[] through `*this` (deque's front, back and clear): chosen under the binding,
// its element returned by reference or destroyed by name.
#include <deque>
#include <stdio.h>
#include <string>
#include <vector>

static int sum(const std::deque<int> &d) { return d.front() + d.back(); }

int main() {
    std::deque<std::string> a;
    for (int i = 0; i < 40; i++) a.push_back(std::string(i % 7 + 1, 'a' + i % 26));
    a.push_front("first");
    std::string f = a.front(), b = a.back();
    a.back() = "last";
    a.pop_back();
    std::deque<std::vector<int> > v;
    for (int i = 0; i < 20; i++) v.push_back(std::vector<int>(i, i));
    size_t n = 0;
    for (size_t i = 0; i < v.size(); i++) n += v[i].size();
    v.clear();
    std::deque<int> d;
    for (int i = 0; i < 300; i++) d.push_back(i * 2);
    d.front() = 7;
    printf("%s %s %d %s %d %d %d\n", f.c_str(), b.c_str(), (int)a.size(), a.back().c_str(), (int)n, (int)v.size(), sum(d));
    return 0;
}
