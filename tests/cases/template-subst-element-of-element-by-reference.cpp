// `return m[i][j];` and `return *p[i];` returning a class element by reference, where m is a pointer to pointers and p an array
// of pointers under the binding (deque's operator[]): the element's class found through each subscript, the body made.
#include <stdio.h>
#include <deque>
#include <string>
struct Cell { int v; };
template <class T> struct Grid {
    T **rows;
    T *picks[2];
    T &at(int r, int c) { return rows[r][c]; }
    const T &pick(int i) const { return *picks[i]; }
};
int main() {
    Cell a[2] = { { 1 }, { 2 } }, b[2] = { { 3 }, { 4 } };
    Cell *r[2] = { a, b };
    Grid<Cell> g = { r, { &b[1], &a[0] } };
    g.at(1, 0).v += 10;
    std::deque<std::string> d;
    d.push_back("ab"); d.push_back("cd"); d.push_front("xy");
    const std::deque<std::string> &c = d;
    d[1] += "!";
    printf("%d %d %d %s %s %s\n", g.at(1, 0).v, g.pick(0).v, g.pick(1).v, d[0].c_str(), c[1].c_str(), d.back().c_str());
    return 0;
}
