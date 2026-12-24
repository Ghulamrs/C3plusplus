// cx-mend10: the same of an enumeration in a class local to the template ([dcl.enum]/5).
template <class T> int f(T) { struct Q { enum S : char { L = sizeof(T) * 100 }; }; return Q::L; }
int main() { return f('a') + f(1); }
