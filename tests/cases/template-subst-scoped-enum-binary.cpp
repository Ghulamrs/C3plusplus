// `t < 4` under a binding where T is a scoped enumeration is ill-formed: the enumeration converts only with a cast
// ([dcl.enum]/10). Both modes refuse it with the parser's own words; under substitution the back end alone used to stop it.
#include <cstdio>

enum class Level { Low, High = 5 };

template <class T> bool below(T t) { return t < 4; }

int main() {
    std::printf("%d\n", (int)below(Level::Low));
    return 0;
}
