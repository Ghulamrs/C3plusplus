#include <cstdio>
#include <chrono>
int main() {
    using namespace std::chrono;
    hours h(2); minutes m = h; seconds s = h; milliseconds ms = m; microseconds us = s; nanoseconds ns = ms;
    duration<double> ds = h; duration<double, std::milli> dms = us; duration<float, std::ratio<60> > fm = s; duration<double, std::ratio<3600> > dh = ms;
    duration<long long, std::ratio<1, 30> > frames = seconds(2); duration<int, std::ratio<1, 3> > thirds = duration<short>(4);
    duration<double, std::ratio<7, 3> > odd = seconds(14); duration<long double> ld = ms; duration<float, std::micro> fu = ns;
    duration<double, std::ratio<1, 1000> > same = dms; duration<float> fromd = ds; duration<double> fromi = duration<int, std::ratio<5, 2> >(4);
    std::printf("%lld %lld %lld %lld %lld %g %g %g %g %lld %d %g %Lg %g %g %g %g\n", (long long)m.count(), (long long)s.count(), (long long)ms.count(), (long long)us.count(), (long long)(ns.count() / 1000000), ds.count(), dms.count(),
        (double)fm.count(), dh.count(), (long long)frames.count(), thirds.count(), odd.count(), ld.count(), (double)fu.count(), same.count(), (double)fromd.count(), fromi.count());
    return 0;
}
