#include <cstdio>
#include <cstdint>
#include <vector>
struct B { int b; virtual ~B() {} };
struct D : B { int d; };
template <class T> long long viaVoid(T *p) { return *static_cast<long long *>(static_cast<void *>(p)); }
template <class T> int down(T *p) { D *q = static_cast<D *>(p); return q->d; }
template <class T> int downRef(T &r) { D &q = static_cast<D &>(r); const B &c = static_cast<const B &>(r); return q.d + c.b; }
template <class T> long long sum(const std::vector<T> &v) { long long s = 0; for (std::size_t i = 0; i < v.size(); i++) s += static_cast<long long>(v[i]) * static_cast<int>(i + 1); return s; }
template <class T> double avg(const std::vector<T> &v) { return static_cast<double>(sum(v)) / static_cast<double>(v.size()); }
template <class T> unsigned char lo(T t) { return static_cast<unsigned char>(static_cast<unsigned>(t) & 0xffu); }
template <class T> long long tern(T t) { return t > 0 ? static_cast<long long>(t) : static_cast<long long>(-t) * 2; }
template <class T> long long arg(T t) { long long a[2] = { static_cast<long long>(t), static_cast<long long>(t) + 1 }; return a[0] * a[1]; }
template <class T, class U> U two(T t) { return static_cast<U>(static_cast<long long>(t) * 3); }
template <class T> int64_t neg(T t) { return -static_cast<int64_t>(t); }
template <class T> uint64_t shl(T t) { return static_cast<uint64_t>(t) << 40; }
template <class T> long long cmp(T t) { return (static_cast<long long>(t) > 2147483647LL) + (static_cast<unsigned long long>(t) > 4294967295ULL) * 2; }
int main() {
    long long big = 0x1122334455667788LL; D d; d.b = 3; d.d = 4; B *bp = &d;
    std::vector<double> vd; vd.push_back(1e10); vd.push_back(2.5); vd.push_back(-3e9);
    std::vector<unsigned> vu; vu.push_back(4000000000u); vu.push_back(7);
    std::printf("%llx %d %d %lld %lld %.3f %.3f\n", viaVoid(&big), down(bp), downRef(*bp), sum(vd), sum(vu), avg(vd), avg(vu));
    std::printf("%d %d %lld %lld %lld %lld\n", (int)lo(0x1234), (int)lo(-1.0f < 0 ? 513L : 0L), tern(3e10), tern(-3e10), arg(3000000000.0), arg(100000LL));
    std::printf("%lld %d %g %lld %llu %lld %lld %lld\n", two<double, long long>(3e9), (int)two<int, unsigned char>(100), two<float, double>(2.5f), (long long)neg(3e9), (unsigned long long)shl(3), cmp(3e9), cmp(5e9), cmp(7));
    return 0;
}
