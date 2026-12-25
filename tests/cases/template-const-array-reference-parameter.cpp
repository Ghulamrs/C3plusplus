// `const T (&)[N]` in a class template, beside a member array it binds to: the Microsoft name spells an array const by its elements.
#include <cstdio>

struct Coin {
    int cents;
};

template <class T, int N>
struct Purse {
    T items[N];
    struct Whole {
        int length;
        const T *first;
        Whole(const T (&a)[N]) : length(N), first(a) {}
    };
    int room() const { return Whole(items).length; }
    const T *front() const { return Whole(items).first; }
    int same(const T (&other)[N]) const { return &other[0] == items; }
};

template <class T, int N>
int lengthOf(const T (&)[N]) { return N; }

int main() {
    Purse<Coin, 4> coins;
    Purse<int, 3> plain;
    coins.items[0].cents = 7;
    plain.items[0] = 8;
    std::printf("%d %d %d %d\n", coins.room(), coins.front()->cents, plain.room(), *plain.front());
    std::printf("%d %d %d\n", coins.same(coins.items), plain.same(plain.items), lengthOf(coins.items));
    return 0;
}
