// Two lines cut from template-friend-template-spellings (cx-w122-probes/e1), refused by 99a006e1 for no reason of friends:
// a parameter of function type in a function template ("expected ','"), and a pack expanded over Q<Vs> & ("expected a type").
#include <cstdio>
template <class T> struct Q {
    int w;
    Q() : w(3) {}
};
template <class X> int fn(Q<X> &q, int f(int)) { return f(q.w); }
template <class... Vs> int pk(Q<Vs> &... q) { int a[] = { q.w... }; return a[0] + (int)sizeof...(Vs); }
int inc(int k) { return k + 1; }
int main() {
    Q<int> q; Q<char> c;
    std::printf("%d %d\n", fn(q, inc), pk(q, c));
    return 0;
}
