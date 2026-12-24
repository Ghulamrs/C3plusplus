// The nearest valid neighbours of the refusals: a private destructor within reach - the class's own static member, a
// friend's - or not used at all, and a const static member its class or its definition does initialise.
extern "C" int printf(const char *, ...);

class Own { ~Own() {} public: int a; static Own one; };
Own Own::one;
class Friendly { ~Friendly() {} friend struct Holder; public: int a; };
struct Holder { static Friendly f; };
Friendly Holder::f;
class Closed { ~Closed() {} public: int a; };
template <class T> struct Unused { static T m; int z; };
template <class T> T Unused<T>::m;
template <class T> class Self { ~Self() {} public: T a; static Self one; };
template <class T> Self<T> Self<T>::one;

struct Ctor { int a; Ctor() : a(3) {} };
struct Nsdmi { int a = 4; };
struct Empty {};
struct Plain { int a; };
template <class T> struct C { static const T m; };
template <class T> const T C<T>::m;
struct K { static const Nsdmi n; static const Empty e; static const Plain p; static const int i = 5; };
const Nsdmi K::n;
const Empty K::e;
const Plain K::p = {};
const int K::i;

int main() {
    Unused<Closed> u;
    u.z = 6;
    const int *i = &K::i;
    printf("%d %d %d %d\n", Own::one.a, Holder::f.a, u.z, Self<int>::one.a);
    printf("%d %d %d %d\n", C<Ctor>::m.a, K::n.a, K::p.a, *i);
    return 0;
}
