#include <cstdio>
#include <type_traits>

struct Box {
    int v;
    template <class F, class = typename std::enable_if<!std::is_same<typename std::decay<F>::type, Box>::value>::type>
    explicit Box(F f) : v(static_cast<int>(f) * 2) {}
};

template <class T, class = typename std::enable_if<std::is_integral<T>::value>::type>
int twice(T t) { return t + t; }

int main() {
    Box a(3);
    Box b(4.5);
    Box c(a);
    std::printf("%d %d %d %d\n", a.v, b.v, c.v, twice(21));
    return 0;
}
