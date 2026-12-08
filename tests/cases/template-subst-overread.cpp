// A member body naming a member of another class the read named over the class's parameter (m8r5e9).
#include <stdio.h>

template <typename T> struct Cell {
    T value;
    Cell *next;
    T get() const { return value; }
};

template <typename T> struct Util {
    static T twice(T v) { return v + v; }
};

template <typename T> struct Link {
    T value;
    Link *next;
};

template <typename T> struct Chain {
    Cell<T> *head;
    void push(Cell<T> *c, T v) { c->value = v; c->next = head; head = c; }
    T sum() const {
        T s = 0;
        for (const Cell<T> *c = head; c != 0; c = c->next) s += c->value;
        return s;
    }
    T first() const { return head->get(); }
    T twice() const { return Util<T>::twice(head->value); }
    T last() const {
        const Link<T> *l = reinterpret_cast<const Link<T> *>(head);
        while (l->next != 0) l = l->next;
        return l->value;
    }
    int count() const {
        int n = 0;
        for (Cell<T> *c = head; c != 0; c = c->next) n++;
        return n;
    }
};

int main() {
    Cell<int> x[3];
    Cell<double> y[3];
    Chain<int> a = { 0 };
    Chain<double> b = { 0 };
    for (int i = 0; i < 3; i++) {
        a.push(&x[i], i + 2);
        b.push(&y[i], i + 2.0);
    }
    printf("%d %d %d %d %d\n", a.sum(), a.first(), a.count(), a.twice(), a.last());
    printf("%.1f %.1f %d %.1f %.1f\n", b.sum(), b.first(), b.count(), b.twice(), b.last());
    return 0;
}
