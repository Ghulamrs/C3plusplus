// Elements of a data member that is an array, or an array of arrays, of the bound type: read, assigned, compared and returned by
// reference, through implicit `this`, `this->` and another object of the class, const or not.
#include <cstdio>

struct Cell {
    int v;
    bool operator==(const Cell &o) const { return v == o.v; }
    bool operator!=(const Cell &o) const { return v != o.v; }
};

struct Money {
    int cents;
    Money() : cents(0) {}
    Money(int c) : cents(c) {}
    Money &operator=(const Money &o) { cents = o.cents; ++assigned; return *this; }
    static int assigned;
};
int Money::assigned = 0;
bool operator==(const Money &a, const Money &b) { return a.cents == b.cents; }
bool operator!=(const Money &a, const Money &b) { return !(a == b); }

template <class T, int R, int C>
class Board {
    T at_[R][C];
    T last_[C];
    mutable T seen_[2][1];

public:
    T &at(int r, int c) { return at_[r][c]; }
    const T &at(int r, int c) const { return at_[r][c]; }
    const T &seen() const { return seen_[1][0]; }
    void put(int r, int c, const T &v) { at_[r][c] = v; }
    void keep(int r) {
        for (int c = 0; c < C; ++c) last_[c] = at_[r][c];
    }
    void see(int r, int c) const { seen_[1][0] = this->at_[r][c]; }
    void take(const Board &o) {
        for (int r = 0; r < R; ++r)
            for (int c = 0; c < C; ++c) at_[r][c] = o.at_[r][c];
    }
    void swapRow(Board &o, int r) {
        for (int c = 0; c < C; ++c) {
            last_[c] = o.at_[r][c];
            o.at_[r][c] = at_[r][c];
            this->at_[r][c] = last_[c];
        }
    }
    int apart(const Board &o) const {
        int n = 0;
        for (int r = 0; r < R; ++r)
            for (int c = 0; c < C; ++c)
                if (at_[r][c] != o.at_[r][c]) ++n;
        return n;
    }
    bool sameLast(const Board &o) const {
        for (int c = 0; c < C; ++c)
            if (!(o.last_[c] == last_[c])) return false;
        return true;
    }
};

int number(int v) { return v; }
int number(const Cell &c) { return c.v; }
int number(const Money &m) { return m.cents; }

template <class T>
void play(const char *name, const T &one, const T &two) {
    Board<T, 2, 3> a, b;
    for (int r = 0; r < 2; ++r)
        for (int c = 0; c < 3; ++c) a.put(r, c, one);
    b.take(a);
    b.at(1, 2) = two;
    a.keep(0);
    b.keep(1);
    const Board<T, 2, 3> &k = b;
    k.see(1, 2);
    std::printf("%s apart %d last %d seen %d\n", name, a.apart(b), a.sameLast(b) ? 1 : 0, number(k.seen()));
    a.swapRow(b, 1);
    std::printf("%s %d %d %d\n", name, number(a.at(1, 2)), number(k.at(1, 2)), a.apart(b));
}

int main() {
    Cell c = { 4 }, d = { 9 };
    play("int", 1, 2);
    play("cell", c, d);
    play("money", Money(150), Money(275));
    std::printf("assigned %d\n", Money::assigned);
    return 0;
}
