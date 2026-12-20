#include <cstdint>
#include <cstdio>

template <class T> long long wide(T t) { return static_cast<long long>(t) * 3; }
template <class T> unsigned narrow(T t) { return static_cast<unsigned char>(t) + 1u; }
template <class T> double scaled(T t) { return static_cast<double>(t) / 4; }
template <class T> intmax_t most(T t) { return static_cast<intmax_t>(t) << 33; }

int main() {
    std::printf("%lld %u %.2f %lld\n", wide(3000000000.0), narrow(511), scaled(7), static_cast<long long>(most(3)));
    return 0;
}
