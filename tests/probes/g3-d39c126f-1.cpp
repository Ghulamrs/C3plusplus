#include <cstdio>
#include <chrono>
int main() {
    using namespace std::chrono;
    steady_clock::time_point a(nanoseconds(5000)), b(nanoseconds(1500));
    typedef time_point<system_clock, milliseconds> mpoint; typedef time_point<steady_clock, duration<double> > fpoint;
    mpoint m1(milliseconds(900)), m2(milliseconds(250)); fpoint f1(duration<double>(2.75)), f2(duration<double>(0.5));
    nanoseconds d = a - b, e = b - a; milliseconds md = m1 - m2; duration<double> fd = f1 - f2;
    mpoint m3 = m1 + milliseconds(100), m4 = m1 - milliseconds(1000); fpoint f3 = f1 + duration<double>(0.25);
    milliseconds dd = md + md - milliseconds(1), neg = -md; seconds twice = seconds(3) + seconds(3), half = seconds(9) - seconds(5); long long rat = 3;
    milliseconds rem = milliseconds(900) - milliseconds(750); duration<double> fs = fd + fd;
    m1 += milliseconds(5); f2 -= duration<double>(0.25);
    std::printf("%lld %lld %lld %g %lld %lld %g %lld %lld %lld %lld %lld %lld %g %lld %g\n", (long long)d.count(), (long long)e.count(), (long long)md.count(), fd.count(), (long long)m3.time_since_epoch().count(), (long long)m4.time_since_epoch().count(),
        f3.time_since_epoch().count(), (long long)dd.count(), (long long)neg.count(), (long long)twice.count(), (long long)half.count(), rat, (long long)rem.count(), fs.count(), (long long)m1.time_since_epoch().count(), f2.time_since_epoch().count());
    return 0;
}
