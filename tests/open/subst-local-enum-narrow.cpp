// Accepted under -templates=subst alone (the replay refuses; main 4faf4b91 too): an enumerator over sizeof(T) that its fixed
// underlying type cannot hold ([dcl.enum]/5). Run with CXX1="./cxx3.exe -templates=subst". cx-rvT.
template <class T> int f(T) { enum class S : char { L = sizeof(T) * 100 }; return static_cast<int>(S::L); }
int main() { return f('a') + f(1); }
