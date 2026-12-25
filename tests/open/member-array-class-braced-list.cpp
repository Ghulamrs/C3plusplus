// A braced list of values on a member array of a class: refused by name, '= {}' alone being taken.
extern "C" int printf(const char *, ...);
struct Row { int at, len; };
struct Table {
    Row rows[3] = { { 1, 2 }, { 3, 4 } };
    int n;
    Table() : n(3) {}
    explicit Table(int k) : rows{ { k, k }, { k, k }, { k, k } }, n(k) {}
    int sum() const { return rows[0].at + rows[0].len + rows[1].at + rows[1].len + rows[2].at + rows[2].len + n; }
};
int main() {
    Table a, b(5);
    printf("table %d %d\n", a.sum(), b.sum());
    return 0;
}
