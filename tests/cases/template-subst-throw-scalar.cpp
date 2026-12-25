// cx-m87au: a `throw` of a scalar that is no name, in a made body - a literal, a built-in operator over literals and names: the
// exception object is the value itself, with no copy for the read to record ([except.throw]/3).
#include <stdio.h>

template <class T> T checked(T t) {
    if (t > 8) throw 7;
    if (t < 0) throw 2.5;
    if (t == 3) throw 'x';
    if (t == 4) throw -4 * 2 + 1;
    if (t == 5) throw true;
    return t;
}
template <class T> T valued(T t) {
    if (t == 4) throw -t * 2 + 1;
    return t;
}
template <class T> struct Step {
    T v;
    int go() const { try { return static_cast<int>(checked(v)) + 1; } catch (int e) { throw e + 100; } }
    int at(int k) const { if (k > v) throw k - 1; return k; }
};

template <class T> void run(T t) {
    try { printf("%d\n", static_cast<int>(checked(t))); }
    catch (int e) { printf("int %d\n", e); }
    catch (double e) { printf("double %g\n", e); }
    catch (char e) { printf("char %c\n", e); }
    catch (bool e) { printf("bool %d\n", e); }
}
template <class T> void runValued(T t) {
    try { printf("%d\n", static_cast<int>(valued(t))); }
    catch (int e) { printf("int %d\n", e); }
    catch (double e) { printf("double %g\n", e); }
    catch (char e) { printf("char %c\n", e); }
    catch (bool e) { printf("bool %d\n", e); }
}

int main() {
    run(1);
    run(9);
    run(-1);
    run(3);
    run(4);
    run(5);
    run(2.0);
    run(-0.5);
    runValued(4);
    runValued(4.0);
    runValued(2);
    Step<int> s = { 9 }, q = { 2 };
    try { printf("%d\n", q.go()); printf("%d\n", s.go()); } catch (int e) { printf("int %d\n", e); }
    try { printf("%d\n", q.at(1)); printf("%d\n", q.at(6)); } catch (int e) { printf("int %d\n", e); }
    return 0;
}
