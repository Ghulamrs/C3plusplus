// A named cast to a const arithmetic type inside a template: the made body's cast has the type as written, so both modes
// (-templates=subst and not) convert alike - tests/subst.sh same holds the code equal (was g3-497dc186-1, cx-mend3b).
#include <cstdio>
template <class T> long long plain(T t) { return static_cast<const int>(t); }
template <class T> long long added(T t) { return static_cast<const int>(t) + 1; }
template <class T> long long narrow(T t) { return static_cast<const short>(t) * 2; }
template <class T> long long own(T t) { return static_cast<const T>(t); }
template <class T> double real(T t) { return static_cast<const double>(t) / 4; }
template <class T> long long both(T t) { return static_cast<int>(t) + static_cast<const long long>(t); }
int main() {
    std::printf("%lld %lld %lld %lld\n", plain(65537), plain(2.75), added(-1), added('a'));
    std::printf("%lld %lld %lld %lld\n", narrow(70000), narrow((short)5), own(9), own('b'));
    std::printf("%.3f %.3f %lld %lld\n", real(3), real(2.5), both(7), both(8LL));
    return 0;
}
