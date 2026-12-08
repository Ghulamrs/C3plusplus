// A member body naming a member of another class the read named over the class's parameter (m8r5e9).
#include <stdio.h>

template <typename T> struct Cell {
    T value;
    Cell *next;
    T get() const;
};
template <typename T> T Cell<T>::get() const { return value; }

template <typename T> struct Chain {
    Cell<T> cells[3];
    Cell<T> *head;
    Chain();
    T sum() const;
    T first() const;
    int count() const;
};
template <typename T> Chain<T>::Chain() : head(0) {
    for (int i = 0; i < 3; i++) {
        cells[i].value = T(i + 2);
        cells[i].next = head;
        head = &cells[i];
    }
}
template <typename T> T Chain<T>::sum() const {
    T s = T();
    for (const Cell<T> *c = head; c != 0; c = c->next) s += c->value;
    return s;
}
template <typename T> T Chain<T>::first() const { return head->get(); }
template <typename T> int Chain<T>::count() const {
    int n = 0;
    for (Cell<T> *c = head; c != 0; c = c->next) n++;
    return n;
}

int main() {
    Chain<int> a;
    Chain<double> b;
    printf("%d %d %d\n", a.sum(), a.first(), a.count());
    printf("%.1f %.1f %d\n", b.sum(), b.first(), b.count());
    return 0;
}
