// [basic.scope.proto]: two parameters of one list share its scope, in a declaration as in a definition.
struct T { int v; T(int, int); };
int main() {
    int k = 5;
    T f(int(k), int(k));
    return k;
}
