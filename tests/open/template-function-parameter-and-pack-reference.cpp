// One line cut from template-friend-template-spellings (cx-w122-probes/e1), refused by 99a006e1 for no reason of friends:
// a pack expanded over Q<Vs> & ("expected a type"). Its other line, a parameter of function type, is tests/cases/function-type-parameter.
#include <cstdio>
template <class T> struct Q {
    int w;
    Q() : w(3) {}
};
template <class... Vs> int pk(Q<Vs> &... q) { int a[] = { q.w... }; return a[0] + (int)sizeof...(Vs); }
int main() {
    Q<int> q; Q<char> c;
    std::printf("%d\n", pk(q, c));
    return 0;
}
