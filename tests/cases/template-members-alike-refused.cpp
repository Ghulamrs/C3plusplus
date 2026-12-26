// cx-m87cd: `take(T)` beside `take(int *)` with T an array is one member declared twice ([class.mem]/1, [dcl.fct]/5).
template <class T> struct Row {
    int take(T a) { return a[0]; }
    int take(int *a) { return a[1]; }
};
int main() {
    int a[3] = { 7, 8, 9 };
    Row<int[3]> r;
    return r.take(a);
}
