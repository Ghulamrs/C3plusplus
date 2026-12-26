// cx-m87cd: naming `Row<int>` behind a pointer needs no complete class and makes none ([temp.inst]/1); cxx3 makes it and refuses it.
template <class T> struct Row {
    int take(T a) { return 0; }
    int take(int a) { return 1; }
};
int main() {
    Row<int> *r = 0;
    return r == 0 ? 0 : 1;
}
