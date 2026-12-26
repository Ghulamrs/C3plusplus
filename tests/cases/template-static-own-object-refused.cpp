// A static data member defined with another specialization of its class than it was declared with, [basic.link]/10.
template <class T> struct Only { T value; static Only one; };
template <class T> Only<T *> Only<T>::one;

int main() { return Only<int>::one.value; }
