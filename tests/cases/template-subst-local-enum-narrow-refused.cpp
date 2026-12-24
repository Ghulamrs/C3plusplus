// cx-mend10: an enumerator over sizeof(T) is held to its fixed underlying type under each binding ([dcl.enum]/5).
template <class T> int f(T) { enum class S : char { L = sizeof(T) * 100 }; return static_cast<int>(S::L); }
int main() { return f('a') + f(1); }
