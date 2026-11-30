// M8.1, the review's M5, M2 and M1 in the read's tree: a comma over a dependent operand is dependent and its call
// waits; `.template cv<int>` keeps `template` and its arguments; a left-out base's member is reached as `this->nb` and
// `B<T>::nb`, both dependent (unqualified `nb` is refused at the read since R4-b - tests/cases/two-phase-dependent-base-*).
int g(int v) { return v; }
template <class T> int comma(T x, int k) { return g((x += 1, k)); }
template <class T> int member(T b, int k) { return b.template cv<int>(k) + b.cv(k); }
template <class T> struct B { int nb; };
template <class T> struct C : B<T> { int f() { this->nb = 1; return g(B<T>::nb) + this->nb; } };
int main() { return 0; }
