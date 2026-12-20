#include <cstdio>
template <class T> struct Lex {
    enum Tok { End, Num, Id = 5, Punct };
    static const int limit = 3;
    T extra;
    Tok classify(char c) const {
        switch (c) {
        case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9': return Num;
        case '_': case 'a': case 'z': return Id;
        case '\0': return End;
        default: return Punct;
        }
    }
    int weight(Tok t) const { switch (t) { case End: return 0; case Num: return (int)sizeof(T); case Id: return limit; case Punct: break; } return -1; }
    template <class U> int duff(U *to, const U *from, int count) const {
        int n = (count + 3) / 4, copied = 0;
        switch (count % 4) {
        case 0: do { *to++ = *from++; copied++;
        case 3:      *to++ = *from++; copied++;
        case 2:      *to++ = *from++; copied++;
        case 1:      *to++ = *from++; copied++;
                } while (--n > 0);
        }
        return copied;
    }
    int state(const char *s) const {
        int st = 0, out = 0;
        for (; *s; s++) {
            switch (st) {
            case 0: if (classify(*s) == Num) { st = 1; out += 1; } else if (classify(*s) == Id) { st = 2; out += 10; } break;
            case 1: if (classify(*s) != Num) { st = 0; s--; } else out += 100; break;
            case 2: switch (classify(*s)) { case Id: case Num: out += 1000; break; default: st = 0; } break;
            }
        }
        return out;
    }
};
template <class T> const int Lex<T>::limit;
int main() {
    Lex<int> a; Lex<double> b; Lex<char> c;
    printf("%d %d %d %d\n", a.classify('7'), b.classify('z'), c.classify('+'), a.classify('\0'));
    printf("%d %d %d %d\n", a.weight(Lex<int>::Num), b.weight(Lex<double>::Num), c.weight(Lex<char>::Id), a.weight(Lex<int>::Punct));
    char from[11] = "abcdefghij", to[11] = {0}; long lf[7] = {1, 2, 3, 4, 5, 6, 7}, lt[7] = {0};
    int n1 = a.duff(to, from, 10), n2 = b.duff(lt, lf, 7);
    printf("%d %s %d %ld\n", n1, to, n2, lt[6]);
    printf("%d %d\n", a.state("a1 22 z_9+3"), c.state("12ab 7"));
    return 0;
}
