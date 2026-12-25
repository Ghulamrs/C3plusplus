// A growable array with new[] and delete[], a range check that throws, and a friend operator+ in the class.
#include <cstdio>

struct OutOfRange {
    int index;
    int size;
    OutOfRange(int i, int n) : index(i), size(n) {}
};

struct Money {
    int cents;
    Money() : cents(0) {}
    explicit Money(int c) : cents(c) {}
    friend Money operator+(const Money &a, const Money &b) { return Money(a.cents + b.cents); }
    friend bool operator<(const Money &a, const Money &b) { return a.cents < b.cents; }
};

template <class T>
class Array {
    T *data_;
    int size_;
    int room_;

    void grow() {
        int room = room_ ? room_ * 2 : 4;
        T *d = new T[room];
        for (int i = 0; i < size_; ++i)
            d[i] = data_[i];
        delete[] data_;
        data_ = d;
        room_ = room;
    }

public:
    Array() : data_(0), size_(0), room_(0) {}
    Array(const Array &o) : data_(new T[o.room_ ? o.room_ : 1]), size_(o.size_), room_(o.room_ ? o.room_ : 1) {
        for (int i = 0; i < size_; ++i)
            data_[i] = o.data_[i];
    }
    ~Array() { delete[] data_; }
    Array &operator=(const Array &o) {
        if (this != &o) {
            T *d = new T[o.room_ ? o.room_ : 1];
            for (int i = 0; i < o.size_; ++i)
                d[i] = o.data_[i];
            delete[] data_;
            data_ = d;
            size_ = o.size_;
            room_ = o.room_ ? o.room_ : 1;
        }
        return *this;
    }
    void push(const T &x) {
        if (size_ == room_)
            grow();
        data_[size_] = x;
        ++size_;
    }
    int size() const { return size_; }
    T &at(int i) {
        if (i < 0 || i >= size_)
            throw OutOfRange(i, size_);
        return data_[i];
    }
    const T &operator[](int i) const { return data_[i]; }
    T &operator[](int i) { return data_[i]; }

    friend Array operator+(const Array &a, const Array &b) {
        Array r(a);
        for (int i = 0; i < b.size_; ++i)
            r.push(b.data_[i]);
        return r;
    }
};

template <class T>
T total(const Array<T> &a) {
    T s = T();
    for (int i = 0; i < a.size(); ++i)
        s = s + a[i];
    return s;
}

template <class T>
const T &largest(const Array<T> &a) {
    int best = 0;
    for (int i = 1; i < a.size(); ++i)
        if (a[best] < a[i])
            best = i;
    return a[best];
}

template <class T>
T *boxed(const T &v) {
    return new T(v);
}

int main() {
    Array<int> a;
    for (int i = 0; i < 10; ++i)
        a.push(i * 3);
    std::printf("size %d total %d largest %d\n", a.size(), total(a), largest(a));
    try {
        a.at(3) = 100;
        std::printf("at 3: %d\n", a.at(3));
        std::printf("at 10: %d\n", a.at(10));
    } catch (const OutOfRange &e) {
        std::printf("out of range: %d of %d\n", e.index, e.size);
    }

    Array<int> b(a);
    b[0] = -1;
    Array<int> c = a + b;
    std::printf("joined %d, first %d, middle %d\n", c.size(), c[0], c[10]);
    b = c;
    std::printf("assigned %d total %d\n", b.size(), total(b));

    Array<Money> m;
    m.push(Money(250));
    m.push(Money(1999));
    m.push(Money(1));
    std::printf("money %d largest %d\n", total(m).cents, largest(m).cents);
    try {
        m.at(-1).cents = 0;
    } catch (const OutOfRange &e) {
        std::printf("out of range: %d of %d\n", e.index, e.size);
    }

    int *pi = boxed(41);
    Money *pm = boxed(Money(5));
    double *pd = new double();
    std::printf("%d %d %.1f\n", *pi + 1, pm->cents, *pd);
    delete pi;
    delete pm;
    delete pd;
    return 0;
}
