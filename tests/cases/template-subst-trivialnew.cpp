// R5: a member template's body building `new F(std::move(f))` of a lambda whose copy is trivial: f's bytes, made from the read.
#include <cstdio>
#include <utility>

template <class R> struct Holder {
    void *target_;
    template <class F> Holder(F f) : target_(new F(std::move(f))) {}
    template <class F> R run(int i) { return (*static_cast<F *>(target_))(i); }
};

int main() {
    int k = 3;
    auto times = [k](int i) { return i * k; };
    Holder<int> h(times);
    std::printf("%d\n", h.run<decltype(times)>(5));
    return 0;
}
