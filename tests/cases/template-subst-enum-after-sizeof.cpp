// A member enumerator one after, or over, one that is `sizeof(T)`: value-dependent as it is ([temp.dep.constexpr]/2), so a class made
// from the read takes the binding's value, not the read's stand-in, in the enumeration, a bound and a body (cx-m87az).
extern "C" int printf(const char *, ...);

template <class T> struct Block {
    enum { One = 1, Bytes = sizeof(T), After = Bytes + 1, Last };
    char room[After];
    static int last() { return Last; }
};

template <class T> struct Slots {
    enum Count { Pair = static_cast<int>(sizeof(T)) * 2, Next };
    int slot[Next];
    int count() const { return Next - Pair + static_cast<int>(sizeof slot / sizeof slot[0]); }
};

template <int N> struct Ring {
    enum { Size = N + 1 };
    char data[Size];
    int length() const { return Size; }
};

int main() {
    printf("%d %d %d\n", (int)Block<char>::After, (int)Block<int>::After, (int)Block<double>::After);
    printf("%d %d %d\n", (int)sizeof(Block<char>), (int)sizeof(Block<int>), (int)sizeof(Block<double>));
    printf("%d %d\n", Block<int>::last(), Block<double>::last());
    Slots<short> s;
    Slots<double> d;
    Ring<6> r;
    printf("%d %d %d\n", (int)Slots<double>::Next, s.count(), d.count());
    printf("%d %d\n", (int)sizeof r, r.length());
    return 0;
}
