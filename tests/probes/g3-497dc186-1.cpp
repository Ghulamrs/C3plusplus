#include <cstdio>
#include <cstdint>
#include <cstddef>
enum Small { S0, S1, S2 };
typedef unsigned short U16;
template <class T> long long f1(T t) { return static_cast<short>(t) * 2; }
template <class T> long long f2(T t) { return static_cast<signed char>(t) - 1; }
template <class T> long long f3(T t) { return static_cast<unsigned>(t) / 2; }
template <class T> long long f4(T t) { return static_cast<bool>(t) + 10; }
template <class T> double f5(T t) { return static_cast<float>(t) / 3; }
template <class T> long long f6(T t) { return static_cast<unsigned long long>(t) >> 60; }
template <class T> long long f7(T t) { return static_cast<U16>(t) + static_cast<const int>(t); }
template <class T> long long f8(T t) { return static_cast<Small>(t) == S2 ? 7 : 8; }
template <class T> long long f9(T t) { return static_cast<std::size_t>(t) % 1000; }
template <class T> long long f10(T t) { return static_cast<char>(t) < 0 || static_cast<unsigned char>(t) > 127; }
template <class T> double f11(T t) { return static_cast<long double>(t) * 0.5L; }
template <class T> long long f12(T t) { return static_cast<int>(t) + static_cast<long>(t) + static_cast<int64_t>(t) + static_cast<uint8_t>(t) + static_cast<int16_t>(t) + static_cast<uint32_t>(t); }
template <class T> long long f13(T t) { return static_cast<long long>(static_cast<float>(t)) - static_cast<long long>(static_cast<double>(t)); }
template <class T> int f14(T t) { return sizeof(static_cast<char>(t)) * 100 + sizeof(static_cast<long long>(t)) * 10 + sizeof(static_cast<short>(t)); }
int main() {
    std::printf("%lld %lld %lld %lld %lld %lld\n", f1(70000), f1(-1.9), f2(300), f2(200.0), f3(-2), f3(4000000000.0));
    std::printf("%lld %lld %lld %.6f %.6f %lld %lld\n", f4(0.25), f4(256), f4(0), f5(1), f5(16777217), f6(-1), f6(-1LL));
    std::printf("%lld %lld %lld %lld %lld %lld\n", f7(65537), f7(-1), f8(2), f8(2.9), f9(-1), f9(123456.7));
    std::printf("%lld %lld %.3f %.3f %lld %lld %lld %lld %d %d\n", f10(200), f10(100), f11(3), f11(1e300), f12(-3), f12(300.75), f13(16777217), f13(123456789012LL), f14(1), f14(2.5));
    return 0;
}
