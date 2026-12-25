// A histogram over keyed samples: static helpers, two of one name, called by name with an argument of the element's type.
#include <cstdio>

struct Reading {
    int station;
    int tenths;
    Reading() : station(0), tenths(0) {}
    Reading(int s, int t) : station(s), tenths(t) {}
};

inline int keyOf(int v) { return v; }
inline int keyOf(const Reading &r) { return r.tenths / 10; }

template <class T>
class Histogram {
    struct Cell {
        T sample;
        Cell *next;
        Cell(const T &s, Cell *n) : sample(s), next(n) {}
    };
    Cell **bins_;
    int nbins_;
    int low_, width_;
    unsigned total_;

    Histogram(const Histogram &);
    Histogram &operator=(const Histogram &);

    static int clamp(int at, int n) { return at < 0 ? 0 : at >= n ? n - 1 : at; }
    static int bin(int key, int low, int width) { return (key - low) / width; }
    static int bin(const T &v, int low) { return keyOf(v) - low; }
    int binOf(const T &v) const { return clamp(bin(bin(v, low_), 0, width_), nbins_); }
    static bool odd(const T &v) { return keyOf(v) % 2 != 0; }

public:
    Histogram(int low, int width, int n) : bins_(new Cell *[n]), nbins_(n), low_(low), width_(width), total_(0) {
        for (int i = 0; i < nbins_; ++i)
            bins_[i] = 0;
    }
    ~Histogram() {
        for (int i = 0; i < nbins_; ++i)
            while (bins_[i]) {
                Cell *dead = bins_[i];
                bins_[i] = dead->next;
                delete dead;
            }
        delete[] bins_;
    }
    void add(const T &v) {
        int at = binOf(v);
        bins_[at] = new Cell(v, bins_[at]);
        ++total_;
    }
    int height(int at) const {
        int n = 0;
        for (Cell *c = bins_[at]; c; c = c->next)
            ++n;
        return n;
    }
    int odds() const {
        int n = 0;
        for (int i = 0; i < nbins_; ++i)
            for (Cell *c = bins_[i]; c; c = c->next)
                if (odd(c->sample))
                    ++n;
        return n;
    }
    // Every sample moved to the bin a wider histogram gives it.
    void widen(int width) {
        Cell *all = 0;
        for (int i = 0; i < nbins_; ++i)
            while (bins_[i]) {
                Cell *c = bins_[i];
                bins_[i] = c->next;
                c->next = all;
                all = c;
            }
        width_ = width;
        while (all) {
            Cell *c = all;
            all = c->next;
            int at = binOf(c->sample);
            c->next = bins_[at];
            bins_[at] = c;
        }
    }
    void print(const char *what) const {
        std::printf("%s (%u):", what, total_);
        for (int i = 0; i < nbins_; ++i)
            std::printf(" %d", height(i));
        std::printf("; odd keys %d\n", odds());
    }
};

int main() {
    Histogram<int> ages(0, 10, 6);
    const int sample[] = {3, 17, 25, 31, 31, 44, 58, 62, 99, -4, 12, 29};
    for (unsigned i = 0; i < sizeof sample / sizeof sample[0]; ++i)
        ages.add(sample[i]);
    ages.print("ages by ten");
    ages.widen(20);
    ages.print("ages by twenty");

    Histogram<Reading> heat(10, 5, 5);
    heat.add(Reading(1, 123));
    heat.add(Reading(2, 187));
    heat.add(Reading(1, 214));
    heat.add(Reading(3, 305));
    heat.add(Reading(2, 99));
    heat.add(Reading(4, 251));
    heat.print("heat by five");
    heat.widen(10);
    heat.print("heat by ten");
    return 0;
}
