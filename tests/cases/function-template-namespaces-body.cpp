// A function template's body reads names in its own namespace, whichever others declare a template of its name.
extern "C" int printf(const char *, ...);
namespace a {
int plain(int) { return 1; }
template <class T> int help(T) { return 1; }
template <class T> int run(T t) { return help(t) * 100 + help(1) * 10 + plain(0); }
int go() { return run(2.5); }
}
namespace b {
int plain(int) { return 2; }
template <class T> int help(T) { return 2; }
template <class T> int run(T t) { return help(t) * 100 + help(1) * 10 + plain(0); }
int go() { return run(2.5); }
namespace c {
int plain(int) { return 4; }
template <class T> int help(T) { return 4; }
template <class T> int run(T t) { return help(t) * 100 + help(1) * 10 + plain(0); }
int go() { return run(2.5); }
}
}
namespace {
int plain(int) { return 3; }
template <class T> int help(T) { return 3; }
template <class T> int run(T t) { return help(t) * 100 + help(1) * 10 + plain(0); }
int go() { return run(2.5); }
}
int main() {
    printf("%d %d %d %d\n", a::go(), b::go(), b::c::go(), go());
    printf("%d %d %d\n", a::run(1), b::run(1), b::c::run('c'));
    return 0;
}
