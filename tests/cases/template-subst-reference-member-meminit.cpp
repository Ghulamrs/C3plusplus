#include <mutex>
#include <string>
#include <cstdio>

template <class T> class Hold {
public:
    explicit Hold(T &t) : t_(t), c_(t) {}
    void bump() { t_ += t_; }
    const T &seen() const { return c_; }
private:
    T &t_;
    const T &c_;
};

template <class T> struct View {
    View(const T &t, int n) : t_(t), n_(n) {}
    const T &t_;
    int n_;
};

int main() {
    std::mutex m;
    int k = 3;
    {
        std::lock_guard<std::mutex> g(m);
        k++;
    }
    std::string s("ab");
    Hold<std::string> h(s);
    h.bump();
    Hold<int> hi(k);
    hi.bump();
    View<std::string> v(s, 2);
    std::printf("%d %s %s %d %s %d\n", k, s.c_str(), h.seen().c_str(), hi.seen(), v.t_.c_str(), v.n_);
}
