// A class template's array bounds over its enumerators that are over sizeof(T), one after another and across enumerations, over a
// division and a shift by a parameter, and of two and three dimensions whose first alone is over the parameters.
extern "C" int printf(const char *, ...);

template <class T> struct Block {
    enum { Room = 64, Per = sizeof(T), Many = Room / Per, Spare };
    enum Shape { Rows = Many / 4 + 1, Cols = 3 };
    T held[Many];
    char raw[Per > 2 ? Per : 2];
    T grid[Rows][Cols];
    static int many() { return Many; }
    static int spare() { return Spare * 10 + Rows; }
    void fill(T v) { for (int i = 0; i < Many; i++) held[i] = v; }
    T sum() const { T t = T(); for (int i = 0; i < Many; i++) t = t + held[i]; return t; }
    void set(int r, int c, T v) { grid[r][c] = v; }
    T get(int r, int c) const { return grid[r][c]; }
};

template <int Bits, class T> struct Table {
    enum { Size = 1 << (Bits - 1), Mask = Size - 1, Quarter = 256 / Bits };
    T slot[Size];
    short depth[Quarter][2][3];
    struct Page { T line[Size][2]; int used; };
    Page page;
    Table() { for (int i = 0; i < Size; i++) slot[i] = T(i * 2); page.used = Size; }
    T at(unsigned h) const { return slot[h & Mask]; }
    int pages() const { return page.used + Quarter; }
    void put(int i, T v) { page.line[i][1] = v; depth[i][1][2] = static_cast<short>(i); }
    T back(int i) const { return page.line[i][1]; }
};

template <class T> void show(T v) {
    Block<T> b;
    b.fill(v);
    b.set(1, 2, v);
    b.set(0, 1, T(1));
    printf("%d %d %d %d\n", b.many(), b.spare(), static_cast<int>(b.sum()), static_cast<int>(b.get(1, 2)));
    printf("%d %d %d\n", static_cast<int>(sizeof b.held), static_cast<int>(sizeof b.raw), static_cast<int>(sizeof b.grid / sizeof(T)));
}

int main() {
    show('\1');
    show(static_cast<short>(2));
    show(3);
    show(1.5);
    Table<3, int> t;
    Table<5, short> u;
    t.put(2, 40);
    u.put(7, 50);
    printf("%d %d %d %d\n", t.at(7), u.at(18), t.pages(), u.pages());
    printf("%d %d\n", t.back(2), u.back(7));
    printf("%d %d\n", static_cast<int>(sizeof t.depth / 2), static_cast<int>(sizeof u.page.line / 2));
    return 0;
}
