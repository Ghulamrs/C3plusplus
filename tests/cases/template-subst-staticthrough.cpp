// [expr.ref]/4.3.1: a bound class's static member function called through its object - the object evaluated, then no `this`
#include <stdio.h>

struct Counter {
    static int twice(int x);
    int id;
};
int Counter::twice(int x) { return 2 * x; }

static int touched = 0;

template<class T> struct User {
    T held;
    T *where;
    T &ref();
    T *ptr();
    int viaObject(int x) { return held.twice(x); }
    int viaPointer(int x) { return where->twice(x); }
    int viaSide(T *arr, int x) { int i = 0; int r = arr[i++].twice(x); return r + i * 100; }
    int viaCall(int x) { int a = ref().twice(x); return a + ptr()->twice(x); }
};
template<class T> T &User<T>::ref() { touched += 1; return held; }
template<class T> T *User<T>::ptr() { touched += 10; return where; }

template<class T> int callIt(T &t, T *p, int x) { return t.twice(x) + p->twice(x + 1); }

int main() {
    Counter shared;
    shared.id = 3;
    User<Counter> u;
    u.held.id = 1;
    u.where = &shared;
    Counter arr[2];
    int a = u.viaObject(3), b = u.viaPointer(4), c = u.viaSide(arr, 5), d = u.viaCall(6), e = callIt(shared, &shared, 7);
    printf("%d %d %d %d %d\n", a, b, c, d, e);
    printf("touched %d\n", touched);
    return 0;
}
