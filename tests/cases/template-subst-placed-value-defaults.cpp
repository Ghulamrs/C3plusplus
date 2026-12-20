#include <cstdio>
#include <memory>
#include <string>
#include <vector>
template <class T, class... A> std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(args...)); }
struct Slot {
    std::string name;
    int offset;
    int member = -1;
    Slot(std::string name = std::string("ab"), int offset = 7) : name(name), offset(offset) {}
};
int main() {
    std::vector<Slot> v;
    v.resize(3);
    v.push_back(Slot("x", 4));
    std::unique_ptr<Slot> p = make_owned<Slot>();
    std::printf("%d\n", (int)v.size() * 10 + v[1].member + v[3].offset + (int)v[3].name.size() + (int)v[0].name.size() + p->offset);
}
