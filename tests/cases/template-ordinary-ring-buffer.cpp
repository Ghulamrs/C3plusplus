// A ring buffer over new[] and delete[]: of an int, a plain struct, a class with constructors, and one with a destructor.
#include <cstdio>

struct Point {
    int x;
    int y;
};

struct Money {
    int cents;
    Money();
    explicit Money(int c);
};

Money::Money() : cents(0) {}
Money::Money(int c) : cents(c) {}

struct Tracked {
    static int live;
    int id;
    Tracked();
    Tracked(const Tracked &o);
    Tracked &operator=(const Tracked &o);
    ~Tracked();
};

int Tracked::live = 0;
Tracked::Tracked() : id(0) { ++live; }
Tracked::Tracked(const Tracked &o) : id(o.id) { ++live; }
Tracked &Tracked::operator=(const Tracked &o) {
    id = o.id;
    return *this;
}
Tracked::~Tracked() { --live; }

template <class T>
class Ring {
    T *slots_;
    int room_;
    int head_;
    int count_;

    Ring(const Ring &);
    Ring &operator=(const Ring &);

public:
    explicit Ring(int room) : slots_(new T[room]), room_(room), head_(0), count_(0) {}
    ~Ring() { delete[] slots_; }

    bool full() const { return count_ == room_; }
    bool empty() const { return count_ == 0; }
    int count() const { return count_; }

    void put(const T &v) {
        int at = (head_ + count_) % room_;
        slots_[at] = v;
        if (full())
            head_ = (head_ + 1) % room_;
        else
            ++count_;
    }
    T take() {
        T v = slots_[head_];
        head_ = (head_ + 1) % room_;
        --count_;
        return v;
    }
    const T &peek(int i) const { return slots_[(head_ + i) % room_]; }

    void resize(int room) {
        T *fresh = new T[room];
        int kept = count_ < room ? count_ : room;
        for (int i = 0; i < kept; ++i)
            fresh[i] = peek(i);
        delete[] slots_;
        slots_ = fresh;
        room_ = room;
        head_ = 0;
        count_ = kept;
    }
};

template <class T>
void release(T *p) {
    delete[] p;
}

int main() {
    Ring<int> a(4);
    for (int i = 1; i <= 6; ++i)
        a.put(i * 10);
    std::printf("ints %d:", a.count());
    while (!a.empty())
        std::printf(" %d", a.take());
    std::printf("\n");

    Ring<Point> p(3);
    for (int i = 0; i < 5; ++i) {
        Point q = { i, i * i };
        p.put(q);
    }
    p.resize(2);
    std::printf("points %d: (%d,%d) (%d,%d)\n", p.count(), p.peek(0).x, p.peek(0).y, p.peek(1).x, p.peek(1).y);

    Ring<Money> m(2);
    m.put(Money(150));
    m.put(Money(275));
    m.put(Money(400));
    m.resize(5);
    m.put(Money(1));
    std::printf("money %d: %d %d %d\n", m.count(), m.peek(0).cents, m.peek(1).cents, m.peek(2).cents);

    {
        Ring<Tracked> t(3);
        Tracked one;
        one.id = 7;
        t.put(one);
        t.put(one);
        std::printf("tracked %d live %d first %d\n", t.count(), Tracked::live, t.peek(0).id);
        t.resize(6);
        std::printf("resized live %d\n", Tracked::live);
    }
    std::printf("after live %d\n", Tracked::live);

    release(new int[3]);
    release(new Point[2]);
    release(new Money[2]);
    release(new Tracked[4]);
    std::printf("released live %d\n", Tracked::live);
    return 0;
}
