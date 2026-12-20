#include <cstdio>
#include <chrono>
int main() {
    using namespace std::chrono;
    nanoseconds n(7999999999LL); hours h(2); duration<double, std::milli> fm(1234.5); duration<float> fs(90.5f); duration<int, std::ratio<1, 3> > third(10);
    seconds a = duration_cast<seconds>(n); milliseconds b = duration_cast<milliseconds>(n); minutes c = duration_cast<minutes>(h); hours d = duration_cast<hours>(minutes(179));
    seconds e = duration_cast<seconds>(fm); duration<double> f = duration_cast<duration<double> >(n); duration<double, std::ratio<60> > g = duration_cast<duration<double, std::ratio<60> > >(fs);
    minutes i = duration_cast<minutes>(fs); seconds j = duration_cast<seconds>(third); duration<int, std::ratio<1, 3> > k = duration_cast<duration<int, std::ratio<1, 3> > >(seconds(5));
    duration<long long, std::ratio<7, 3> > l = duration_cast<duration<long long, std::ratio<7, 3> > >(seconds(100));
    microseconds m = duration_cast<microseconds>(milliseconds(-3)); seconds neg = duration_cast<seconds>(milliseconds(-1999));
    duration<short, std::milli> sh = duration_cast<duration<short, std::milli> >(seconds(30));
    duration<unsigned, std::micro> un = duration_cast<duration<unsigned, std::micro> >(seconds(4000));
    std::printf("%lld %lld %lld %lld %lld %.4f %.4f %lld %lld %d %lld %lld %lld %d %u\n", (long long)a.count(), (long long)b.count(), (long long)c.count(), (long long)d.count(), (long long)e.count(), f.count(), g.count(),
        (long long)i.count(), (long long)j.count(), k.count(), (long long)l.count(), (long long)m.count(), (long long)neg.count(), (int)sh.count(), un.count());
    return 0;
}
