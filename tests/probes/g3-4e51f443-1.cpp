#include <cstdio>
#include <chrono>
int main() {
    using namespace std::chrono;
    hours h(3); minutes mi = h; seconds s = mi; milliseconds ms = s; microseconds us = ms; nanoseconds ns = us;
    duration<double> ds = ms; duration<float, std::milli> fm = s; duration<double, std::ratio<60> > dmin = seconds(90);
    duration<long long, std::ratio<1, 50> > ticks = seconds(2);
    duration<double, std::ratio<3600> > dh = minutes(90);
    seconds back = duration_cast<seconds>(ns) + duration_cast<seconds>(dmin);
    minutes sum = minutes(h) + minutes(5);
    bool lt = ms < milliseconds(seconds(10801)), eq = seconds(h) == seconds(10800);
    std::printf("%lld %lld %lld %lld %lld %g %g %g %lld %g %lld %lld %d %d\n", (long long)mi.count(), (long long)s.count(), (long long)ms.count(), (long long)us.count(),
        (long long)(ns.count() / 1000000000LL), ds.count(), (double)fm.count(), dmin.count(), (long long)ticks.count(), dh.count(), (long long)back.count(), (long long)sum.count(), (int)lt, (int)eq);
    return 0;
}
