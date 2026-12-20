#include "Vm.h"

#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#if !defined(_WIN32)
#include <dirent.h>
#include <glob.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace vm {

namespace {

// a call, not sizeof in the condition: cl /W4 calls a constant condition C4127
bool hostLongDoubleIsDouble() { return sizeof(long double) <= 8; }
// The host's long double is x87's own (64 bits of significand, the ten bytes in memory as the target lays them).
bool hostX87() {
    const long double one = 1, tiny = one / 9223372036854775808.0L;
    return !hostLongDoubleIsDouble() && one + tiny != one && one + tiny / 2 == one;
}
bool fromX87(std::uint64_t significand, unsigned signExp, long double &out) {
    if (hostX87()) {
        unsigned char b[32] = {};
        const std::uint16_t se = static_cast<std::uint16_t>(signExp);
        std::memcpy(b, &significand, 8);
        std::memcpy(b + 8, &se, 2);
        std::memcpy(&out, b, sizeof(long double));
        return true;
    }
    double d = 0;
    if (!x87ToDouble(significand, signExp, d)) return false;
    out = d;
    return true;
}
void toX87(long double v, std::uint64_t &significand, unsigned &signExp) {
    if (!hostX87()) { doubleToX87(static_cast<double>(v), significand, signExp); return; }
    unsigned char b[32] = {};
    std::uint16_t se = 0;
    std::memcpy(b, &v, sizeof(long double));
    std::memcpy(&significand, b, 8);
    std::memcpy(&se, b + 8, 2);
    signExp = se;
}
std::uint64_t mask(std::uint64_t v, int w) { return w >= 8 || w <= 0 ? v : v & ((1ULL << (8 * w)) - 1); }
long long sext(std::uint64_t v, int w) {
    if (w >= 8 || w <= 0) return static_cast<long long>(v);
    const std::uint64_t sign = 1ULL << (8 * w - 1);
    v = mask(v, w);
    return static_cast<long long>((v ^ sign) - sign);
}
double asD(std::uint64_t v) { double d; std::memcpy(&d, &v, 8); return d; }
std::uint64_t ofD(double d) { std::uint64_t v; std::memcpy(&v, &d, 8); return v; }
std::uint64_t mulHigh(std::uint64_t a, std::uint64_t b) {
    const std::uint64_t al = a & 0xffffffffULL, ah = a >> 32, bl = b & 0xffffffffULL, bh = b >> 32;
    const std::uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    const std::uint64_t mid = (ll >> 32) + (lh & 0xffffffffULL) + (hl & 0xffffffffULL);
    return hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
}

// Which of libstdc++'s exception classes `sym` is what() of, 5 for none (Machine::native's table).
std::size_t whatOf(const std::string &sym) {
    static const char *const mangled[] = {"St9exception", "St8bad_cast", "St13bad_exception", "St9bad_alloc", "St20bad_array_new_length"};
    for (std::size_t n = 0; n < 5; n++) if (sym == std::string("_ZNK") + mangled[n] + "4whatEv") return n;
    return 5;
}

struct Stop { int status; std::string why; bool refused; };
struct Escaped { std::size_t e; };     // an exception no handler above a native's own call took (Machine::escapes)

// x87's 64-bit significand rounds where a double's 53 bits may not: the double's answer stands only where it is exact.
bool exactLong(double a, double b, double v, ir::Op op) {
    if (std::isnan(v) || (std::isinf(v) && !std::isinf(a) && !std::isinf(b) && !(op == ir::Op::FDiv && b == 0))) return false;
    if (std::isinf(v) || std::isinf(a) || std::isinf(b)) return true;
    if (op == ir::Op::FAdd || op == ir::Op::FSub) {
        const double c = op == ir::Op::FAdd ? b : -b, back = v - a;
        return (a - (v - back)) + (c - back) == 0;     // Knuth's two-sum: the rounding error
    }
    if (op == ir::Op::FMul) return std::fma(a, b, -v) == 0;
    return b == 0 || std::fma(v, b, -a) == 0;
}

int classify(int n, int c) {     // called, never taken by address: a C library may make them macros
    switch (n) {
    case 0: return isdigit(c);  case 1: return isalpha(c);  case 2: return isalnum(c);  case 3: return isupper(c);
    case 4: return islower(c);  case 5: return isxdigit(c); case 6: return isprint(c);  case 7: return ispunct(c);
    case 8: return iscntrl(c);  case 9: return isgraph(c);  case 10: return toupper(c); default: return tolower(c);
    }
}

// <ctype.h>: the host's own answer, as the host-built program gets it; EOF and bytes past 255 answer 0 (or stay).
bool ctype(const std::string &sym, const std::vector<std::uint64_t> &args, std::uint64_t &ret) {
    static const char *const names[] = {"isdigit", "isalpha", "isalnum", "isupper", "islower", "isxdigit", "isprint",
                                        "ispunct", "iscntrl", "isgraph", "toupper", "tolower"};
    for (int n = 0; n < 12; n++) {
        if (sym != names[n] || args.empty()) continue;
        const long long c = sext(args[0], 4);
        ret = mask(static_cast<std::uint64_t>(c >= 0 && c <= 255 ? classify(n, static_cast<int>(c)) : n >= 10 ? c : 0), 4);
        return true;
    }
    return false;
}

// `hidden`: where a class result goes - the caller's slot or its own result pointer, 0 for none.
// `extra`: the variadic words past the frame, a word each, which va_start points at.
struct Frame {
    int func; long long pc; long long base; std::vector<std::uint64_t> regs; std::uint32_t result; std::uint64_t hidden;
    long long extra;
};

class Machine {
public:
    explicit Machine(const Image &image) : img(image), mem(static_cast<std::size_t>(kMemory), 0) {
        std::memcpy(&mem[static_cast<std::size_t>(kDataBase)], image.data.data(), image.data.size());
        stackTop = (kDataBase + static_cast<long long>(image.data.size()) + 4095) / 4096 * 4096;
        stackEnd = stackTop + kStack;
        heapTop = stackEnd;
    }
    int run();

private:
    const Image &img;
    std::vector<std::uint8_t> mem;
    long long stackTop, stackEnd, heapTop;
    long long steps = 0;
    std::vector<long double> longs = std::vector<long double>(1, 0.0L);     // a long double register's values; 0 is 0
    std::uint64_t newLong(long double v) {
        if (longs.size() >= 8u * 1000 * 1000) refuse("more than 8 million long double values made");
        longs.push_back(v);
        return longs.size() - 1;
    }
    long double asLong(std::uint64_t reg) const { return reg < longs.size() ? longs[static_cast<std::size_t>(reg)] : 0.0L; }
    std::uint64_t longBin(long double a, long double b, ir::Op op) {     // the host's x87, else a double where exact
        const long double v = op == ir::Op::FAdd ? a + b : op == ir::Op::FSub ? a - b : op == ir::Op::FMul ? a * b : a / b;
        if (!hostX87() && !exactLong(static_cast<double>(a), static_cast<double>(b), static_cast<double>(v), op))
            refuse("a long double a double cannot hold, on a host with no x87 long double");
        return newLong(v);
    }
    // A native takes an x87 long double only as printf's argument and gives one only as strtold's result.
    void nativeLongs(const std::string &sym, const CallSite &s) {
        const bool prints = sym == "printf" || sym == "fprintf" || sym == "sprintf" || sym == "snprintf";
        for (const ArgKind &k : s.args) if (k.fl == 16 && !prints) refuse("a long double passed to '" + sym + "'");
        if ((s.retFl == 16) != (sym == "strtold")) refuse("a long double from '" + sym + "', or strtold where a long double is a double");
    }
    std::vector<Frame> frames;
    std::vector<std::vector<std::uint64_t> > spare_;     // popped frames' register files, reused by the next calls
    std::vector<std::vector<std::uint64_t> > argSpare_;  // calls' argument lists, reused
    std::vector<std::uint64_t> held_;                    // an edge's parallel move, reused by every edge
    void edge(Frame &fr, const EdgeMove &m) {
        held_.clear();
        for (const std::uint32_t from : m.from) held_.push_back(fr.regs[from]);
        for (std::size_t n = 0; n < m.to.size(); n++) fr.regs[m.to[n]] = held_[n];
        fr.pc = m.target;
    }
    static std::string capReason() { return "the " + std::to_string(kMaxSteps / 1000000) + "-million-step cap"; }
    void popFrame() {
        if (spare_.size() < 256) spare_.push_back(std::move(frames.back().regs));
        frames.pop_back();
    }
    std::vector<std::pair<std::uint64_t, std::uint64_t> > exits, threadExits;    // atexit's function and argument; the thread's
    // An exception: its object, type_info and destructor, the handler's adjusted pointer, its catches begun.
    struct Exc { std::uint64_t obj, tinfo, dtor, adjusted; int count; bool rethrown; };
    std::vector<Exc> excs;
    std::vector<std::size_t> caught;       // the exceptions whose catch is begun, innermost last
    std::size_t floor_ = 0;                // the innermost execute's first frame: no unwinding below it
    bool unwound = false;                  // a native threw: its caller's frame is already at a pad
    std::size_t escapeFloor_ = static_cast<std::size_t>(-1);     // the floor whose unhandled exception escapes() takes
    std::vector<std::uint64_t> filter_;    // the throw(...) list the last filter landed by allows

    [[noreturn]] void trap(const std::string &why) {
        const std::string in = frames.empty() ? std::string() : " in '" + img.functions[static_cast<std::size_t>(frames.back().func)].symbol + "'";
        throw Stop{0, why + in, false};
    }
    [[noreturn]] void refuse(const std::string &why) { throw Stop{0, why, true}; }
    std::uint8_t *at(std::uint64_t a, std::uint64_t n) {
        if (a < 4096 || a + n > static_cast<std::uint64_t>(kMemory) || a + n < a) trap("an access outside memory");
        return &mem[static_cast<std::size_t>(a)];
    }
    // A width of 1, 2, 4 or 8 is a fixed-size copy the host compiler makes one move (the hot path); others are memcpy's.
    std::uint64_t load(std::uint64_t a, int w) {
        const std::uint8_t *p = at(a, static_cast<std::uint64_t>(w));
        switch (w) {
        case 1: return *p;
        case 2: { std::uint16_t v; std::memcpy(&v, p, 2); return v; }
        case 4: { std::uint32_t v; std::memcpy(&v, p, 4); return v; }
        case 8: { std::uint64_t v; std::memcpy(&v, p, 8); return v; }
        default: { std::uint64_t v = 0; std::memcpy(&v, p, static_cast<std::size_t>(w)); return v; }
        }
    }
    void store(std::uint64_t a, int w, std::uint64_t v) {
        std::uint8_t *p = at(a, static_cast<std::uint64_t>(w));
        switch (w) {
        case 1: *p = static_cast<std::uint8_t>(v); break;
        case 2: { const std::uint16_t x = static_cast<std::uint16_t>(v); std::memcpy(p, &x, 2); break; }
        case 4: { const std::uint32_t x = static_cast<std::uint32_t>(v); std::memcpy(p, &x, 4); break; }
        case 8: std::memcpy(p, &v, 8); break;
        default: std::memcpy(p, &v, static_cast<std::size_t>(w)); break;
        }
    }
    std::string cString(std::uint64_t a) {
        std::string s;
        for (;; a++) { const char c = static_cast<char>(*at(a, 1)); if (c == 0) break; s += c; }
        return s;
    }
    // stderr closed by close(2) is nullptr: what is written to it is dropped, as the host's write fails.
    FILE *stream(std::uint64_t f) {
        if (f == kFileBase) return stdin;
        if (f == kFileBase + 16) return stdout;
        if (f == kFileBase + 32) { std::fflush(stdout); return stderrClosed ? nullptr : stderr; }
        const std::uint64_t k = (f - kFileBase) / 16;
        if (f >= kFileBase + 48 && (f - kFileBase) % 16 == 0 && k - 3 < files.size() && files[k - 3] != nullptr) return files[k - 3];
        refuse("a FILE that is not stdout, stderr or one fopen opened");
    }
    std::vector<FILE *> files;              // fopen's, the VM's FILE kFileBase + 16 x (3 + its index)
    std::vector<void *> dirs;               // opendir's, the VM's DIR kDirBase + 16 x its index; readdir's buffer each
    std::vector<std::uint64_t> dirBuf;
    bool posix(const std::string &sym, const std::vector<std::uint64_t> &args, std::uint64_t &ret);
    bool threads(const std::string &sym, const std::vector<std::uint64_t> &args, std::uint64_t &ret);
    bool msRtti(const std::string &sym, const std::vector<std::uint64_t> &args, std::uint64_t &ret);
    std::uint64_t msLocator(std::uint64_t obj);
    std::vector<std::uint64_t> mutexesHeld;                 // the mutexes locked now
    std::vector<std::pair<std::uint64_t, std::uint64_t> > ended;     // each thread run: its id and its start's result
    std::uint64_t self = 1;                          // the running thread's id, main's 1
    std::vector<std::pair<std::uint64_t, int> > tlsRan;    // a once call's thread and callee (CallSite::once)
    long long tlsShift = 0;                          // the running thread's thread_locals: main's place plus this
    std::vector<std::string> strings(std::uint64_t v) {     // a null-ended vector of C strings, as argv and envp are
        std::vector<std::string> out;
        for (std::uint64_t n = 0; v != 0 && n < 4096; n++) { const std::uint64_t p = load(v + 8 * n, 8); if (p == 0) break; out.push_back(cString(p)); }
        return out;
    }
    std::uint64_t errnoAt = 0;
    std::vector<std::uint64_t> whatAt;      // what() of each class whatOf names
    void setErrno(int e) { if (errnoAt == 0) errnoAt = allocate(4); store(errnoAt, 4, static_cast<std::uint64_t>(static_cast<unsigned>(e))); }
    void write(FILE *to, const void *p, std::size_t n) { if (to != nullptr && n != 0) std::fwrite(p, 1, n, to); }
    bool stderrClosed = false;
    std::uint64_t terminateHandler = 0, unexpectedHandler = 0, newHandler = 0;
    // [except.terminate]: the handler set_terminate gave runs, then abort; with none the runtime's message goes to
    // stderr, which the VM does not write - refused unless close(2) closed it.
    [[noreturn]] void terminate(const std::string &why) {
        if (terminateHandler != 0) {
            const int h = funcIndex(terminateHandler, img.functions.size());
            if (h < 0) trap("a terminate handler that is not a function");
            const std::uint64_t had = terminateHandler;
            terminateHandler = 0;
            execute(h, std::vector<std::uint64_t>(), std::vector<ArgKind>());
            terminateHandler = had;
        } else if (!stderrClosed) refuse(why + " (std::terminate)");
        std::fflush(stdout);
        throw Stop{134, std::string(), false};
    }
    std::uint64_t dynamicCast(std::uint64_t sub, std::uint64_t dst);
    bool fits(std::uint64_t n) const { return n < static_cast<std::uint64_t>(kMemory) && heapTop + static_cast<long long>(n) + 32 <= kMemory; }
    std::uint64_t allocate(std::uint64_t n) {
        if (!fits(n)) trap("the heap is exhausted");
        const long long size = static_cast<long long>((n + 15) / 16 * 16) + 16;
        if (heapTop + size > kMemory) trap("the heap is exhausted");
        const long long block = heapTop + 16;
        heapTop += size;
        return static_cast<std::uint64_t>(block);
    }
    void call(int func, const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds, std::uint32_t result,
              std::uint64_t hidden = 0);
    bool native(const std::string &sym, const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds, std::uint64_t &ret);
    std::string format(const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds, std::size_t from);
    long long scan(const std::string &in, const std::vector<std::uint64_t> &args, std::size_t from, std::size_t &pos);
    std::uint64_t execute(int func, const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds);
    void finish(int status);
    char kind(std::uint64_t ti);
    void findBase(std::uint64_t t, std::uint64_t target, long long off, std::uint64_t whole, int &found, long long &at);
    bool match(std::uint64_t thrown, std::uint64_t c, std::uint64_t obj, std::uint64_t &adj);
    bool lands(const Pad &p, Exc &e, bool searching, long long &sel);
    void raise(std::size_t e, bool search);
    bool escapes(int func, std::size_t &thrown, const std::uint64_t *arg, std::uint64_t *result);
    void endCatch();
    void unexpected(std::size_t e);
    void throwRuntime(const char *name);
    void throwMsBadAlloc();
    // Microsoft's C++ exceptions: each catch begun (its frame, handler block, exception), the exceptions whose cleanup
    // runs, the stack kept below a frame while a thrown object lives in a popped frame, the handler phase one chose.
    struct MsCatch { std::size_t frame; std::uint32_t handler; std::size_t exc; };
    std::vector<MsCatch> msCatches;
    std::vector<std::pair<std::size_t, std::size_t> > msFlight;     // an exception and the frame its cleanup runs in
    long long keep_ = 0;
    std::vector<long long> excKeep;
    std::vector<std::pair<std::size_t, long long> > excTarget;     // by exception: the frame and handler pc phase one chose
    long long callPad(std::size_t k);
    bool msMatch(std::size_t e, const MsHandler &h, std::uint64_t &entry);
    void msBuild(std::size_t e, const MsHandler &h, std::uint64_t entry, std::size_t k);
    void msThrow(std::size_t e);
    void msUnwind(std::size_t e, std::size_t k, long long idx);
    void msAbandon(std::size_t k, const std::vector<std::uint32_t> *around);
    void msEnd(const MsCatch &c, bool abandoned);
    long long scanFile(FILE *f, const std::vector<std::uint64_t> &args, std::size_t from);
    std::size_t exception(std::uint64_t obj) {
        for (std::size_t n = excs.size(); n-- > 0; ) if (excs[n].obj == obj) return n;
        refuse("exceptions: a pointer the runtime threw no exception at");
    }
};

// A type_info's kind by its vtable, a stub of the runtime's: c class, s single base, v several, p pointer, f other.
char Machine::kind(std::uint64_t ti) {
    const std::uint64_t vt = load(ti, 8) - 16;
    static const char *const names[] = {"_ZTVN10__cxxabiv117__class_type_infoE", "_ZTVN10__cxxabiv120__si_class_type_infoE",
        "_ZTVN10__cxxabiv121__vmi_class_type_infoE", "_ZTVN10__cxxabiv119__pointer_type_infoE",
        "_ZTVN10__cxxabiv123__fundamental_type_infoE", "_ZTVN10__cxxabiv116__enum_type_infoE"};
    static const char kinds[] = "csvpff";
    for (int n = 0; n < 6; n++) if (img.stub(names[n]) != 0 && img.stub(names[n]) == vt) return kinds[n];
    return 'u';
}

// Every public base of `t` that is `target`, by the offset of its subobject from `whole` (the object, 0 where it is a
// null pointer): found counts distinct subobjects, a virtual base's offset read from the vtable at `whole + off`.
void Machine::findBase(std::uint64_t t, std::uint64_t target, long long off, std::uint64_t whole, int &found, long long &at) {
    if (t == target) { if (found == 0 || at != off) found++; at = off; return; }
    const char k = kind(t);
    if (k == 'u') refuse("exceptions: a class whose type_info this unit does not define");
    if (k == 's') findBase(load(t + 16, 8), target, off, whole, found, at);
    if (k != 'v') return;
    const std::uint64_t bases = load(t + 20, 4);
    for (std::uint64_t n = 0; n < bases; n++) {
        const long long of = static_cast<long long>(load(t + 32 + 16 * n, 8));
        if ((of & 2) == 0) continue;
        long long by = of >> 8;
        if ((of & 1) != 0) {
            if (whole == 0) refuse("exceptions: a null pointer converted through a virtual base");
            by = static_cast<long long>(load(load(whole + static_cast<std::uint64_t>(off), 8) + static_cast<std::uint64_t>(by), 8));
        }
        findBase(load(t + 24 + 16 * n, 8), target, off + by, whole, found, at);
    }
}

// [except.handle]/3: whether a handler of type_info `c` (0 for catch (...)) catches `thrown`, and the pointer it binds.
bool Machine::match(std::uint64_t thrown, std::uint64_t c, std::uint64_t obj, std::uint64_t &adj) {
    const char tk = kind(thrown);
    if (c == 0 || c == thrown) { adj = tk == 'p' && c != 0 ? load(obj, 8) : obj; return true; }
    const char ck = kind(c);
    if (tk == 'u' || ck == 'u') refuse("exceptions: a type_info of a kind the VM cannot read");
    int found = 0;
    long long at = 0;
    if (tk == 'p' && ck == 'p') {
        const std::uint64_t tp = load(thrown + 24, 8), cp = load(c + 24, 8);
        if ((load(thrown + 16, 4) & ~load(c + 16, 4) & 3) != 0) return false;
        if (tp == cp) { adj = load(obj, 8); return true; }
        const char tpk = kind(tp), cpk = kind(cp);
        if (cpk == 'f' && cString(load(cp + 8, 8)) == "v") {     // [conv.ptr]/2: any object pointer is a void *
            if (tpk == 'u') refuse("exceptions: a pointer the VM cannot read caught as a void pointer");
            adj = load(obj, 8);
            return true;
        }
        if (tpk == 'p' || cpk == 'p' || tpk == 'u' || cpk == 'u') refuse("exceptions: a catch of a pointer the VM cannot match");
        if (std::strchr("csv", tpk) == nullptr || std::strchr("csv", cpk) == nullptr) return false;
        findBase(tp, cp, 0, load(obj, 8), found, at);
        if (found == 1) adj = load(obj, 8) == 0 ? 0 : load(obj, 8) + static_cast<std::uint64_t>(at);
        return found == 1;
    }
    if (ck == 'p' && cString(load(thrown + 8, 8)) == "Dn") refuse("exceptions: a nullptr caught as a pointer");
    if (std::strchr("csv", tk) == nullptr || std::strchr("csv", ck) == nullptr) return false;
    findBase(thrown, c, 0, obj, found, at);
    if (found == 1) adj = obj + static_cast<std::uint64_t>(at);
    return found == 1;
}

// Whether the pad takes the exception, and its selector: a type its chain matches, else 0 where it is a cleanup.
bool Machine::lands(const Pad &p, Exc &e, bool searching, long long &sel) {
    if (!p.refused.empty()) refuse(p.refused);
    for (std::size_t n = 0; n < p.types.size(); n++) {
        std::uint64_t adj = 0;
        if (p.indices[n] < 0 && n < p.allowed.size()) {     // a filter lands where no type of its list catches
            bool ok = false;
            for (std::size_t k = 0; k < p.allowed[n].size() && !ok; k++) ok = match(e.tinfo, p.allowed[n][k], e.obj, adj);
            if (ok) continue;
            if (!searching) filter_ = p.allowed[n];
            sel = p.indices[n];
            return true;
        }
        if (!match(e.tinfo, p.types[n], e.obj, adj)) continue;
        if (!searching) e.adjusted = adj;
        sel = p.indices[n];
        return true;
    }
    sel = 0;
    return p.cleanup && !searching;
}

// The two phases: a handler searched for first (none ends the program, which the VM refuses), then the frames unwound
// to the first pad that lands, its parameters given the exception and the selector.
void Machine::raise(std::size_t e, bool search) {
    long long sel = 0;
    auto padAt = [&](std::size_t k) -> const Pad * {
        const VFunc &f = img.functions[static_cast<std::size_t>(frames[k].func)];
        if (frames[k].pc < 1) return nullptr;
        const VInst &i = f.code[static_cast<std::size_t>(frames[k].pc - 1)];
        if (i.op != VOp::Call && i.op != VOp::CallInd) return nullptr;
        const int pad = f.calls[static_cast<std::size_t>(i.imm)].pad;
        return pad < 0 ? nullptr : &f.pads[static_cast<std::size_t>(pad)];
    };
    if (search) {
        bool found = false;
        for (std::size_t k = frames.size(); k-- > floor_ && !found; ) { const Pad *p = padAt(k); found = p != nullptr && lands(*p, excs[e], true, sel); }
        if (!found && floor_ == escapeFloor_) throw Escaped{e};
        if (!found) terminate("exceptions: an exception no handler catches");
    }
    for (std::size_t k = frames.size(); k-- > floor_; ) {
        const Pad *p = padAt(k);
        if (p == nullptr || !lands(*p, excs[e], false, sel)) continue;
        frames.resize(k + 1);
        Frame &fr = frames.back();
        fr.pc = p->pc;
        fr.regs[p->ptr] = excs[e].obj;
        fr.regs[p->sel] = mask(static_cast<std::uint64_t>(sel), 4);
        unwound = true;
        return;
    }
    refuse("exceptions: an exception unwound out of the runtime's own call");
}

// Itanium's __dynamic_cast: the most-derived object by the vtable's offset-to-top, then `dst` as its one public base
// (non-virtual), 0 where it is none; a base found twice is refused, not guessed.
std::uint64_t Machine::dynamicCast(std::uint64_t sub, std::uint64_t dst) {
    if (sub == 0) return 0;
    const std::uint64_t vptr = load(sub, 8);
    const std::uint64_t whole = sub + load(vptr - 16, 8), dynamic = load(vptr - 8, 8);
    int found = 0;
    long long at = 0;
    findBase(dynamic, dst, 0, whole, found, at);
    if (found > 1) refuse("__dynamic_cast to a base the object holds more than once");
    return found == 1 ? whole + static_cast<std::uint64_t>(at) : 0;
}

// A function the runtime calls (new_handler, unexpected, a thread's start): true with the exception it let out, which
// no frame of its took; else its result in `result`, given one pointer argument where `arg` is not null.
bool Machine::escapes(int func, std::size_t &thrown, const std::uint64_t *arg, std::uint64_t *result) {
    const std::size_t depth = frames.size(), outerFloor = floor_, outerEscape = escapeFloor_;
    escapeFloor_ = depth;
    try {
        ArgKind k = ArgKind(); k.w = 8;
        const std::uint64_t r = arg == nullptr ? execute(func, std::vector<std::uint64_t>(), std::vector<ArgKind>())
                                               : execute(func, std::vector<std::uint64_t>(1, *arg), std::vector<ArgKind>(1, k));
        if (result != nullptr) *result = r;
    } catch (const Escaped &x) {
        frames.resize(depth);
        floor_ = outerFloor;
        escapeFloor_ = outerEscape;
        thrown = x.e;
        return true;
    }
    escapeFloor_ = outerEscape;
    return false;
}

void Machine::endCatch() {
    if (caught.empty()) refuse("exceptions: a catch ended that was never begun");
    Exc &e = excs[caught.back()];
    if (--e.count > 0) return;
    caught.pop_back();
    const Exc done = e;
    if (done.rethrown || done.dtor == 0) return;
    const int dtor = funcIndex(done.dtor, img.functions.size());
    if (dtor < 0) trap("an exception's destructor that is not a function");
    ArgKind k = ArgKind(); k.w = 8;
    execute(dtor, std::vector<std::uint64_t>(1, done.obj), std::vector<ArgKind>(1, k));
}

// The pad of the call frame `k` stands at, -1 for none.
long long Machine::callPad(std::size_t k) {
    const VFunc &f = img.functions[static_cast<std::size_t>(frames[k].func)];
    if (frames[k].pc < 1) return -1;
    const VInst &i = f.code[static_cast<std::size_t>(frames[k].pc - 1)];
    return i.op != VOp::Call && i.op != VOp::CallInd ? -1 : f.calls[static_cast<std::size_t>(i.imm)].pad;
}

// A Microsoft handler takes the exception where its descriptor is one of the ThrowInfo's catchable types (Translator::
// layThrows) and a const thrown pointer meets a const handler; `entry` the catchable type matched, 0 for catch (...).
bool Machine::msMatch(std::size_t e, const MsHandler &h, std::uint64_t &entry) {
    entry = 0;
    if (h.desc == 0) return true;
    const std::uint64_t info = excs[e].tinfo, count = load(info + 4, 4);
    for (std::uint64_t n = 0; n < count; n++) {
        const std::uint64_t at = info + 16 + 32 * n;
        if (load(at, 8) != h.desc) continue;
        if ((load(info, 4) & 1) != 0 && (h.bits & 2) == 0) return false;
        entry = at;
        return true;
    }
    return false;
}

// The catch object built in frame k's slot, as the CRT's __BuildCatchObject: a reference's address, a scalar's bytes
// (a pointer adjusted to its base), a class by its copy constructor or its bytes.
void Machine::msBuild(std::size_t e, const MsHandler &h, std::uint64_t entry, std::size_t k) {
    if (h.slot == 0 || entry == 0) return;
    const std::uint64_t slot = frames[k].regs[h.slot], obj = excs[e].obj;
    const std::uint64_t disp = static_cast<std::uint64_t>(sext(load(entry + 12, 4), 4)), size = load(entry + 16, 8);
    if ((h.bits & 1) != 0) { store(slot, 8, obj + disp); return; }
    if (load(entry + 8, 4) != 0) {
        std::memmove(at(slot, size), at(obj, size), static_cast<std::size_t>(size));
        if (size == 8 && load(slot, 8) != 0) store(slot, 8, load(slot, 8) + disp);
        return;
    }
    const int copy = funcIndex(load(entry + 24, 8), img.functions.size());
    if (load(entry + 24, 8) == 0) { std::memmove(at(slot, size), at(obj + disp, size), static_cast<std::size_t>(size)); return; }
    if (copy < 0) trap("a copy constructor that is not a function");
    ArgKind w = ArgKind(); w.w = 8;
    std::vector<std::uint64_t> a;
    a.push_back(slot); a.push_back(obj + disp);
    execute(copy, a, std::vector<ArgKind>(2, w));
}

// Phase one: the first handler that takes it, frame by frame along each frame's pads; its catch object is built now,
// before any frame unwinds, as the CRT builds it. Then phase two.
void Machine::msThrow(std::size_t e) {
    for (std::size_t k = frames.size(); k-- > floor_; ) {
        for (const std::pair<std::size_t, std::size_t> &c : msFlight)     // [except.terminate]: out of a running cleanup
            if (c.second == k) terminate("exceptions: a destructor that threw while the stack unwound");
        long long idx = callPad(k);
        for (int n = 0; idx >= 0 && n < 256; n++) {
            const Pad &p = img.functions[static_cast<std::size_t>(frames[k].func)].pads[static_cast<std::size_t>(idx)];
            if (!p.refused.empty()) refuse(p.refused);
            if (!p.ms) refuse("exceptions: a Microsoft throw reaching a pad of the Itanium shape");
            std::uint64_t entry = 0;
            for (const MsHandler &h : p.handlers) {
                if (!msMatch(e, h, entry)) continue;
                if (excTarget.size() < excs.size()) excTarget.resize(excs.size(), std::make_pair(static_cast<std::size_t>(0), -1LL));
                excTarget[e] = std::make_pair(k, h.pc);
                msBuild(e, h, entry, k);
                msUnwind(e, frames.size() - 1, -3);
                return;
            }
            idx = p.next;
        }
        if (idx == -2) refuse("exceptions: a Microsoft pad whose way on the VM did not find");
        if (img.functions[static_cast<std::size_t>(frames[k].func)].msNoexcept) terminate("exceptions: an exception leaving a noexcept function");
    }
    if (floor_ == escapeFloor_) throw Escaped{e};
    terminate("exceptions: an exception no handler catches");
}

// Phase two from frame k at pad `idx` (-3 the frame's call's own): a cleanup lands and runs to its cleanupret, the
// handler phase one chose lands; frames with neither are popped.
void Machine::msUnwind(std::size_t e, std::size_t k, long long idx) {
    for (;; k--) {
        if (idx == -3) idx = callPad(k);
        for (int n = 0; idx >= 0 && n < 256; n++) {
            const Pad &p = img.functions[static_cast<std::size_t>(frames[k].func)].pads[static_cast<std::size_t>(idx)];
            const MsHandler *chosen = nullptr;
            for (const MsHandler &h : p.handlers) if (e < excTarget.size() && k == excTarget[e].first && h.pc == excTarget[e].second) chosen = &h;
            if (p.cleanup || chosen != nullptr) {
                frames.resize(k + 1);
                msAbandon(k, &p.around);
                Frame &fr = frames[k];
                if (p.ptr != 0) { fr.regs[p.ptr] = excs[e].obj; fr.regs[p.sel] = 0; }
                fr.pc = chosen != nullptr ? chosen->pc : p.pc;
                if (chosen != nullptr) { const MsCatch c = {k, chosen->block, e}; msCatches.push_back(c); excs[e].rethrown = false; excTarget[e].second = -1; }
                else msFlight.push_back(std::make_pair(e, k));
                unwound = true;
                return;
            }
            idx = p.next;
        }
        if (idx == -2) refuse("exceptions: a Microsoft pad whose way on the VM did not find");
        if (k <= floor_) refuse("exceptions: an exception unwound out of the runtime's own call");
        idx = -3;
    }
}

// The catches an exception leaves as it lands in frame k inside the handlers `around` (null: none), innermost first.
void Machine::msAbandon(std::size_t k, const std::vector<std::uint32_t> *around) {
    while (!msCatches.empty()) {
        const MsCatch c = msCatches.back();
        bool inside = false;
        for (std::size_t n = 0; around != nullptr && c.frame == k && n < around->size(); n++) inside = inside || (*around)[n] == c.handler;
        if (c.frame < k || inside) return;
        msCatches.pop_back();
        msEnd(c, true);
    }
}

// A catch ended: the thrown object destroyed by the ThrowInfo's destructor, unless it was rethrown and goes on.
void Machine::msEnd(const MsCatch &c, bool abandoned) {
    const Exc done = excs[c.exc];
    if (abandoned && done.rethrown) return;
    if (!abandoned) keep_ = excKeep[c.exc];
    if (done.dtor == 0) return;
    const int dtor = funcIndex(done.dtor, img.functions.size());
    if (dtor < 0) trap("an exception's destructor that is not a function");
    ArgKind w = ArgKind(); w.w = 8;
    execute(dtor, std::vector<std::uint64_t>(1, done.obj), std::vector<ArgKind>(1, w));
}

// libstdc++'s std::bad_cast or std::bad_exception thrown: an object of one word, its vtable and type_info the image's stubs.
void Machine::throwRuntime(const char *name) {
    const std::uint64_t vt = img.stub(std::string("_ZTV") + name), ti = img.stub(std::string("_ZTI") + name);
    if (vt == 0 || ti == 0) refuse(std::string("a ") + name + " thrown where the class is the unit's own");
    const std::uint64_t obj = allocate(8);
    store(obj, 8, vt + 16);
    const Exc e = {obj, ti, 0, obj, 0, false};
    excs.push_back(e);
    raise(excs.size() - 1, true);
}

// Microsoft's std::bad_alloc, <new>'s own class: its vftable, "bad allocation" and no free; thrown as _CxxThrowException.
void Machine::throwMsBadAlloc() {
    const std::uint64_t vt = img.stub("ms bad_alloc vftable"), ti = img.stub("ms bad_alloc throw");
    if (vt == 0 || ti == 0) refuse("operator new past the heap on the Microsoft ABI, where the unit throws no std::bad_alloc of its own");
    static const char text[] = "bad allocation";
    const std::uint64_t what = allocate(sizeof text), obj = allocate(24);
    std::memcpy(at(what, sizeof text), text, sizeof text);
    store(obj, 8, vt); store(obj + 8, 8, what); store(obj + 16, 8, 0);
    const Exc e = {obj, ti, load(ti + 8, 8), obj, 0, false};
    excs.push_back(e);
    excKeep.resize(excs.size(), 0);
    excKeep.back() = keep_;
    msThrow(excs.size() - 1);
}

// [except.unexpected]: __cxa_call_unexpected - the exception begun, the handler run; what it throws goes on where the
// filter's list allows it, a std::bad_exception where the list names that, else std::terminate.
void Machine::unexpected(std::size_t e) {
    const std::vector<std::uint64_t> allowed = filter_;
    excs[e].rethrown = false;
    excs[e].count++;
    if (caught.empty() || caught.back() != e) caught.push_back(e);
    if (unexpectedHandler == 0) terminate("std::unexpected");
    const int h = funcIndex(unexpectedHandler, img.functions.size());
    if (h < 0) trap("an unexpected handler that is not a function");
    std::size_t thrown = 0;
    if (!escapes(h, thrown, nullptr, nullptr)) terminate("an unexpected handler that returned");
    endCatch();
    bool bad = false;
    for (const std::uint64_t t : allowed) {
        std::uint64_t adj = 0;
        if (match(excs[thrown].tinfo, t, excs[thrown].obj, adj)) { raise(thrown, true); return; }
        bad = bad || (t != 0 && t == img.stub("_ZTISt13bad_exception"));
    }
    if (bad) { throwRuntime("St13bad_exception"); return; }
    terminate("an exception the unexpected handler threw that the throw(...) list does not allow");
}

void Machine::call(int func, const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds, std::uint32_t result,
                   std::uint64_t hidden) {
    const VFunc &f = img.functions[static_cast<std::size_t>(func)];
    if (!f.defined) {
        if (hidden != 0) refuse("a call to '" + f.symbol + "', a native returning a class");
        std::uint64_t r = 0;
        if (!native(f.symbol, args, kinds, r)) refuse("a call to '" + f.symbol + "', which the VM has no native for");
        if (unwound) { unwound = false; return; }
        if (result != 0) frames.back().regs[result] = r;
        return;
    }
    if (frames.size() > 100000) trap("the call stack is exhausted");
    Frame fr;
    fr.func = func; fr.pc = 0; fr.result = result; fr.hidden = hidden;
    fr.extra = args.size() > f.params.size() ? 8 * static_cast<long long>(args.size() - f.params.size()) : 0;
    fr.base = frames.empty() ? stackTop : frames.back().base + img.functions[static_cast<std::size_t>(frames.back().func)].frameBytes + frames.back().extra;
    if (fr.base < keep_) fr.base = keep_;     // a thrown Microsoft object lives in a frame already popped
    fr.base = (fr.base + f.frameAlign - 1) / f.frameAlign * f.frameAlign;
    if (fr.base + f.frameBytes + fr.extra > stackEnd) trap("the stack is exhausted");
    for (std::size_t n = f.params.size(); n < args.size(); n++) {
        if (kinds[n].object || kinds[n].fl == 16) refuse("a class or a long double passed through '...'");
        store(static_cast<std::uint64_t>(fr.base + f.frameBytes) + 8 * (n - f.params.size()), 8, args[n]);
    }
    // A missing argument would read as 0: the Microsoft static initialiser's call of a constructor with a virtual base, no flag.
    if (args.size() < f.params.size())
        refuse("a call of '" + f.symbol + "' passing " + std::to_string(args.size()) + " of its " + std::to_string(f.params.size()) + " parameters");
    std::memset(&mem[static_cast<std::size_t>(fr.base)], 0, static_cast<std::size_t>(f.frameBytes));
    if (!spare_.empty()) { fr.regs.swap(spare_.back()); spare_.pop_back(); }
    fr.regs.assign(static_cast<std::size_t>(f.registers), 0);
    if (f.sretReg != 0) {
        if (hidden == 0) refuse("a class result with no place given for it");
        fr.regs[f.sretReg] = hidden;
    }
    for (std::size_t n = 0; n < f.params.size() && n < args.size(); n++) {
        std::uint64_t v = args[n];
        if (f.paramSlot[n] >= 0) {
            const std::uint64_t to = static_cast<std::uint64_t>(fr.base + f.paramSlot[n]);
            std::memmove(at(to, f.paramKinds[n].size), at(v, f.paramKinds[n].size), f.paramKinds[n].size);
            v = to;
        }
        fr.regs[f.params[n]] = v;
    }
    frames.push_back(std::move(fr));
}

std::string Machine::format(const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds, std::size_t from) {
    const std::string fmt = cString(args.at(from - 1));
    std::string out;
    std::size_t next = from;
    auto arg = [&]() -> std::size_t { if (next >= args.size()) refuse("printf with fewer arguments than its format"); return next++; };
    for (std::size_t p = 0; p < fmt.size(); p++) {
        if (fmt[p] != '%') { out += fmt[p]; continue; }
        std::string spec = "%";
        p++;
        while (p < fmt.size() && std::strchr("-+ #0", fmt[p]) != nullptr) spec += fmt[p++];
        auto number = [&]() {
            if (p < fmt.size() && fmt[p] == '*') { spec += std::to_string(static_cast<int>(args[arg()])); p++; return; }
            while (p < fmt.size() && fmt[p] >= '0' && fmt[p] <= '9') spec += fmt[p++];
        };
        number();
        if (p < fmt.size() && fmt[p] == '.') { spec += fmt[p++]; number(); }
        int len = 4;
        if (fmt.compare(p, 2, "hh") == 0) { len = 1; p += 2; }
        else if (fmt.compare(p, 2, "ll") == 0) { len = 8; p += 2; }
        else if (p < fmt.size() && fmt[p] == 'h') { len = 2; p++; }
        else if (p < fmt.size() && std::strchr("lzjt", fmt[p]) != nullptr) { len = 8; p++; }
        else if (p < fmt.size() && fmt[p] == 'L') { len = 16; p++; }
        if (p >= fmt.size()) break;
        const char c = fmt[p];
        char buf[512];
        int n = 0;
        if (c == '%') { out += '%'; continue; }
        if (c == 'd' || c == 'i') { const std::size_t a = arg(); n = std::snprintf(buf, sizeof buf, (spec + "lld").c_str(), sext(args[a], len)); }
        else if (std::strchr("uxXo", c) != nullptr) {
            const std::size_t a = arg();
            n = std::snprintf(buf, sizeof buf, (spec + "ll" + c).c_str(), static_cast<unsigned long long>(mask(args[a], len)));
        } else if (c == 'c') { const std::size_t a = arg(); n = std::snprintf(buf, sizeof buf, (spec + "c").c_str(), static_cast<int>(args[a])); }
        else if (std::strchr("feEgGaA", c) != nullptr) {
            const std::size_t a = arg();
            if (kinds[a].fl == 0) refuse("printf of a float conversion given an integer");
            if (len == 16 && img.microsoft && kinds[a].fl == 8 && c != 'a' && c != 'A') len = 8;     // a long double is a double
            if ((len == 16) != (kinds[a].fl == 16) || (len == 16 && (c == 'a' || c == 'A')))
                refuse("printf's %L given no long double, a long double without it, or %La (x87's own digits)");
            if (len == 16) n = std::snprintf(buf, sizeof buf, (spec + "L" + c).c_str(), asLong(args[a]));
            else n = std::snprintf(buf, sizeof buf, (spec + c).c_str(), asD(args[a]));
        } else if (c == 's') {
            const std::string s = cString(args[arg()]);
            const int need = std::snprintf(nullptr, 0, (spec + "s").c_str(), s.c_str());
            std::vector<char> big(static_cast<std::size_t>(need > 0 ? need : 0) + 1);
            std::snprintf(big.data(), big.size(), (spec + "s").c_str(), s.c_str());
            out += big.data();
            continue;
        } else refuse(std::string("printf's %") + c);
        if (n > 0) out.append(buf, static_cast<std::size_t>(n) < sizeof buf ? static_cast<std::size_t>(n) : sizeof buf - 1);
    }
    return out;
}

// sscanf: each conversion asked of the host's own sscanf alone, with %n for what it read; stored at the width its
// length letter names. -1 where the input ends before the first conversion, as C's does.
long long Machine::scan(const std::string &in, const std::vector<std::uint64_t> &args, std::size_t from, std::size_t &pos) {
    const std::string fmt = cString(args.at(from - 1));
    std::size_t next = from;
    pos = 0;
    long long count = 0;
    for (std::size_t p = 0; p < fmt.size(); p++) {
        if (std::isspace(static_cast<unsigned char>(fmt[p]))) { while (pos < in.size() && std::isspace(static_cast<unsigned char>(in[pos]))) pos++; continue; }
        if (fmt[p] != '%' || (p + 1 < fmt.size() && fmt[p + 1] == '%')) {
            if (fmt[p] == '%') p++;
            if (pos >= in.size()) return count == 0 ? -1 : count;
            if (in[pos] != fmt[p]) return count;
            pos++;
            continue;
        }
        p++;
        const bool keep = !(p < fmt.size() && fmt[p] == '*');
        if (!keep) p++;
        std::string width;
        while (p < fmt.size() && fmt[p] >= '0' && fmt[p] <= '9') width += fmt[p++];
        int len = 4;
        if (fmt.compare(p, 2, "hh") == 0) { len = 1; p += 2; }
        else if (fmt.compare(p, 2, "ll") == 0) { len = 8; p += 2; }
        else if (p < fmt.size() && fmt[p] == 'h') { len = 2; p++; }
        else if (p < fmt.size() && std::strchr("lzjt", fmt[p]) != nullptr) { len = 8; p++; }
        else if (p < fmt.size() && fmt[p] == 'L') refuse("sscanf's %L");
        if (p >= fmt.size()) break;
        const char c = fmt[p];
        if (c != 'c' && c != 'n') while (pos < in.size() && std::isspace(static_cast<unsigned char>(in[pos]))) pos++;
        if (c == 'n') { if (keep) store(args.at(next++), len, static_cast<std::uint64_t>(pos)); continue; }
        if (pos >= in.size()) return count == 0 ? -1 : count;
        const char *rest = in.c_str() + pos;
        int used = -1;
        std::uint64_t value = 0;
        if (std::strchr("dioux", c) != nullptr || c == 'X') {
            const std::string spec = "%" + width + std::string("ll") + c + "%n";
            unsigned long long u = 0;
            long long s = 0;
            if (c == 'd' || c == 'i') { if (std::sscanf(rest, spec.c_str(), &s, &used) < 1) return count; value = static_cast<std::uint64_t>(s); }
            else { if (std::sscanf(rest, spec.c_str(), &u, &used) < 1) return count; value = u; }
            if (keep) store(args.at(next++), len, value);
        } else if (std::strchr("feEgGaA", c) != nullptr) {
            double d = 0;
            if (std::sscanf(rest, ("%" + width + "lf%n").c_str(), &d, &used) < 1) return count;
            if (keep && len == 8) store(args.at(next++), 8, ofD(d));
            else if (keep) {
                float x = 0;     // read again as a float: one rounding, as C's %f makes
                std::sscanf(rest, ("%" + width + "f").c_str(), &x);
                std::uint32_t b; std::memcpy(&b, &x, 4); store(args.at(next++), 4, b);
            }
        } else if (c == 's' || c == 'c') {
            std::vector<char> buf(in.size() + 2, 0);
            const std::string spec = "%" + (width.empty() && c == 'c' ? std::string("1") : width) + c + "%n";
            if (std::sscanf(rest, spec.c_str(), buf.data(), &used) < 1) return count;
            if (keep) {
                const std::size_t n = c == 's' ? std::strlen(buf.data()) + 1 : static_cast<std::size_t>(used);
                std::memcpy(at(args.at(next++), n), buf.data(), n);
            }
        } else refuse(std::string("sscanf's %") + c);
        pos += static_cast<std::size_t>(used);
        if (keep) count++;
    }
    return count;
}

// fscanf: the rest of a seekable stream read and scanned, then the stream put back past what was taken; where the
// scan took everything the host's would have met the end too, so the end is read once more to set it.
long long Machine::scanFile(FILE *f, const std::vector<std::uint64_t> &args, std::size_t from) {
    if (f == nullptr) refuse("fscanf of a closed stream");
    const long start = std::ftell(f);
    if (start < 0) refuse("fscanf of a stream the VM cannot seek");
    std::string in;
    for (int c = std::fgetc(f); c != EOF; c = std::fgetc(f)) in += static_cast<char>(c);
    std::size_t pos = 0;
    const long long r = scan(in, args, from, pos);
    std::clearerr(f);
    if (std::fseek(f, start + static_cast<long>(pos), SEEK_SET) != 0) refuse("fscanf of a stream the VM cannot seek");
    if (pos >= in.size()) std::fgetc(f);
    return r;
}

// POSIX's directories on the host's own file system: readdir's entry copied whole into the DIR's buffer in memory,
// the host's struct dirent being the layout the program was built to (the host is the target -run compiles for).
bool Machine::posix(const std::string &sym, const std::vector<std::uint64_t> &args, std::uint64_t &ret) {
#if defined(_WIN32)
    static const char *const names[] = {"mkdir", "rmdir", "unlink", "opendir", "readdir", "closedir", "sysconf", "stat",
                                        "glob", "globfree", "posix_spawn", "posix_spawnp", "waitpid", "realpath", "getcwd"};
    for (const char *n : names) if (sym == n) refuse("'" + sym + "', which the VM has only on a POSIX host");
    (void)args; (void)ret;
    return false;
#else
    const std::uint64_t kDirBase = kFileBase + 0x100000;
    auto need = [&](std::size_t n) { if (args.size() < n) refuse("a call to '" + sym + "' with too few arguments"); };
    auto dir = [&](std::uint64_t d) -> std::size_t {
        const std::uint64_t k = (d - kDirBase) / 16;
        if (d < kDirBase || (d - kDirBase) % 16 != 0 || k >= dirs.size() || dirs[k] == nullptr) refuse("a DIR that opendir did not open");
        return static_cast<std::size_t>(k);
    };
    int r = 0;
    if (sym == "mkdir") { need(2); r = ::mkdir(cString(args[0]).c_str(), static_cast<mode_t>(args[1] & 07777)); }
    else if (sym == "rmdir") { need(1); r = ::rmdir(cString(args[0]).c_str()); }
    else if (sym == "unlink") { need(1); r = ::unlink(cString(args[0]).c_str()); }
    else if (sym == "opendir") {
        need(1); DIR *d = ::opendir(cString(args[0]).c_str());
        if (d == nullptr) { setErrno(errno); ret = 0; return true; }
        dirs.push_back(d);
        dirBuf.push_back(allocate(sizeof(struct dirent)));
        ret = kDirBase + 16 * (dirs.size() - 1);
        return true;
    } else if (sym == "readdir") {
        need(1); const std::size_t k = dir(args[0]);
        const struct dirent *e = ::readdir(static_cast<DIR *>(dirs[k]));
        if (e == nullptr) { ret = 0; return true; }
        std::memcpy(at(dirBuf[k], sizeof(struct dirent)), e, sizeof(struct dirent));
        ret = dirBuf[k];
        return true;
    } else if (sym == "closedir") { need(1); const std::size_t k = dir(args[0]); r = ::closedir(static_cast<DIR *>(dirs[k])); dirs[k] = nullptr; }
    else if (sym == "sysconf") { need(1); const long v = ::sysconf(static_cast<int>(sext(args[0], 4))); if (v == -1) setErrno(errno); ret = static_cast<std::uint64_t>(static_cast<long long>(v)); return true; }
    else if (sym == "stat") {
        need(2); struct stat st;
        std::memset(&st, 0, sizeof st);
        r = stat(cString(args[0]).c_str(), &st);     // unqualified: cxx3 takes `::stat(` for the struct
        if (r == 0) std::memcpy(at(args[1], sizeof st), &st, sizeof st);
    } else if (sym == "glob") {     // the paths copied into memory; the host's glob_t with the copy's vector in it
        need(4); if (args[1] != 0 || args[2] != 0) refuse("glob with flags or an error function");
        glob_t g;
        std::memset(&g, 0, sizeof g);
        const int found = ::glob(cString(args[0]).c_str(), 0, nullptr, &g);
        std::uint64_t v = 0;
        if (g.gl_pathc != 0) v = allocate(8 * (static_cast<std::uint64_t>(g.gl_pathc) + 1));
        for (std::size_t n = 0; n < static_cast<std::size_t>(g.gl_pathc); n++) {
            const std::string s = g.gl_pathv[n];
            const std::uint64_t p = allocate(s.size() + 1);
            std::memcpy(at(p, s.size() + 1), s.c_str(), s.size() + 1);
            store(v + 8 * n, 8, p);
        }
        if (v != 0) store(v + 8 * static_cast<std::uint64_t>(g.gl_pathc), 8, 0);
        glob_t copy = g;
        copy.gl_pathv = nullptr;
        std::memcpy(at(args[3], sizeof copy), &copy, sizeof copy);
        store(args[3] + offsetof(glob_t, gl_pathv), 8, v);
        ::globfree(&g);
        ret = mask(static_cast<std::uint64_t>(found), 4);
        return true;
    } else if (sym == "globfree") ret = 0;
    else if (sym == "posix_spawn" || sym == "posix_spawnp") {     // the host's own process, its arguments read from memory
        need(6); if (args[2] != 0 || args[3] != 0) refuse(sym + " with file actions or attributes");
        std::vector<std::string> av = strings(args[4]), ev = strings(args[5]);
        std::vector<char *> ap, ep;
        for (std::size_t n = 0; n < av.size(); n++) ap.push_back(&av[n][0]);
        for (std::size_t n = 0; n < ev.size(); n++) ep.push_back(&ev[n][0]);
        ap.push_back(nullptr);
        ep.push_back(nullptr);
        std::fflush(stdout);
        pid_t pid = 0;
        const std::string path = cString(args[1]);
        const int made = sym == "posix_spawn" ? ::posix_spawn(&pid, path.c_str(), nullptr, nullptr, ap.data(), ep.data())
                                              : ::posix_spawnp(&pid, path.c_str(), nullptr, nullptr, ap.data(), ep.data());
        if (args[0] != 0) store(args[0], 4, static_cast<std::uint64_t>(static_cast<unsigned>(pid)));
        ret = mask(static_cast<std::uint64_t>(made), 4);
        return true;
    } else if (sym == "waitpid") {
        need(3); int status = 0;
        r = static_cast<int>(::waitpid(static_cast<pid_t>(sext(args[0], 4)), &status, static_cast<int>(sext(args[2], 4))));
        if (r != -1 && args[1] != 0) store(args[1], 4, static_cast<std::uint64_t>(static_cast<unsigned>(status)));
        if (r == -1) setErrno(errno);
        ret = mask(static_cast<std::uint64_t>(r), 4);
        return true;
    } else if (sym == "realpath" || sym == "getcwd") {     // a path into the buffer given, or one allocated where none is
        need(2); std::vector<char> buf(8192, 0);
        const bool ok = sym == "realpath" ? ::realpath(cString(args[0]).c_str(), buf.data()) != nullptr
                                          : ::getcwd(buf.data(), args[1] == 0 || args[1] > buf.size() ? buf.size() : static_cast<std::size_t>(args[1])) != nullptr;
        if (!ok) { setErrno(errno); ret = 0; return true; }
        const std::size_t len = std::strlen(buf.data()) + 1;
        const std::uint64_t to = sym == "realpath" ? args[1] : args[0];
        ret = to != 0 ? to : allocate(len);
        std::memcpy(at(ret, len), buf.data(), len);
        return true;
    }
    else return false;
    if (r != 0) setErrno(errno);
    ret = mask(static_cast<std::uint64_t>(r), 4);
    return true;
#endif
}

bool Machine::native(const std::string &sym, const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds, std::uint64_t &ret) {
    auto need = [&](std::size_t n) { if (args.size() < n) refuse("a call to '" + sym + "' with too few arguments"); };
    if (sym == "printf") { need(1); const std::string s = format(args, kinds, 1); std::fwrite(s.data(), 1, s.size(), stdout); ret = s.size(); }
    else if (sym == "puts") { need(1); const std::string s = cString(args[0]) + "\n"; std::fwrite(s.data(), 1, s.size(), stdout); ret = 1; }
    else if (sym == "putchar") { need(1); std::fputc(static_cast<int>(args[0] & 0xff), stdout); ret = args[0] & 0xff; }
    else if (sym == "sprintf") {
        need(2); const std::string s = format(args, kinds, 2);
        std::memcpy(at(args[0], s.size() + 1), s.c_str(), s.size() + 1); ret = s.size();
    } else if (sym == "malloc") { need(1); if (fits(args[0])) ret = allocate(args[0]); else { setErrno(ENOMEM); ret = 0; } }
    else if (sym == "_Znwm" || sym == "_Znam" || sym == "??2@YAPEAX_K@Z" || sym == "??_U@YAPEAX_K@Z") {
        need(1);     // [new.delete.single]/3: the handler until it clears itself, then bad_alloc
        const bool ms = sym[0] == '?';
        while (!fits(args[0]) && newHandler != 0) {
            const int h = funcIndex(newHandler, img.functions.size());
            if (h < 0) trap("a new_handler that is not a function");
            std::size_t thrown = 0;
            if (escapes(h, thrown, nullptr, nullptr)) {
                if (ms) refuse("a new_handler that throws, on the Microsoft ABI");
                raise(thrown, true); return true;
            }
        }
        if (!fits(args[0]) && !ms) { throwRuntime("St9bad_alloc"); return true; }
        if (!fits(args[0])) { throwMsBadAlloc(); return true; }
        ret = allocate(args[0]);
    }
    else if (sym == "calloc") { need(2); ret = allocate(args[0] * args[1]); }
    else if (sym == "free" || sym == "_ZdlPv" || sym == "_ZdaPv" || sym == "_ZdlPvm" || sym == "_ZdaPvm") ret = 0;
    else if (sym == "??3@YAXPEAX@Z" || sym == "??_V@YAXPEAX@Z" || sym == "??3@YAXPEAX_K@Z" || sym == "??_V@YAXPEAX_K@Z") ret = 0;
    else if (sym == "snprintf") {
        need(3); const std::string s = format(args, kinds, 3);
        if (args[1] != 0) {
            const std::uint64_t n = s.size() < args[1] ? s.size() : args[1] - 1;
            if (n != 0) std::memcpy(at(args[0], n), s.data(), static_cast<std::size_t>(n));
            store(args[0] + n, 1, 0);
        }
        ret = s.size();
    } else if (sym == "isspace") { need(1); ret = std::strchr(" \t\n\v\f\r", static_cast<int>(args[0] & 0xff)) != nullptr && (args[0] & 0xff) != 0; }
    else if (sym == "strchr") {
        need(2); const std::string s = cString(args[0]); const char c = static_cast<char>(args[1] & 0xff);
        const std::size_t p = c == 0 ? s.size() : s.find(c);
        ret = p == std::string::npos ? 0 : args[0] + p;
    } else if (sym == "strrchr") {
        need(2); const std::string s = cString(args[0]); const char c = static_cast<char>(args[1] & 0xff);
        const std::size_t p = c == 0 ? s.size() : s.rfind(c);
        ret = p == std::string::npos ? 0 : args[0] + p;
    } else if (sym == "strlen") { need(1); ret = cString(args[0]).size(); }
    else if (sym == "strcmp") { need(2); const int c = std::strcmp(cString(args[0]).c_str(), cString(args[1]).c_str()); ret = mask(static_cast<std::uint64_t>(c < 0 ? -1 : c > 0), 4); }
    else if (sym == "strncmp") {
        need(3); std::string a, b;
        for (std::uint64_t n = 0; n < args[2]; n++) { const char c = static_cast<char>(*at(args[0] + n, 1)); a += c; if (c == 0) break; }
        for (std::uint64_t n = 0; n < args[2]; n++) { const char c = static_cast<char>(*at(args[1] + n, 1)); b += c; if (c == 0) break; }
        const int c = std::strncmp(a.c_str(), b.c_str(), static_cast<std::size_t>(args[2]));
        ret = mask(static_cast<std::uint64_t>(c < 0 ? -1 : c > 0), 4);
    } else if (sym == "strcpy") { need(2); const std::string s = cString(args[1]); std::memcpy(at(args[0], s.size() + 1), s.c_str(), s.size() + 1); ret = args[0]; }
    else if (sym == "memcpy" || sym == "memmove") { need(3); if (args[2] != 0) std::memmove(at(args[0], args[2]), at(args[1], args[2]), args[2]); ret = args[0]; }
    else if (sym == "memset") { need(3); if (args[2] != 0) std::memset(at(args[0], args[2]), static_cast<int>(args[1] & 0xff), args[2]); ret = args[0]; }
    else if (sym == "memcmp") {
        need(3); const int c = args[2] == 0 ? 0 : std::memcmp(at(args[0], args[2]), at(args[1], args[2]), args[2]);
        ret = mask(static_cast<std::uint64_t>(c < 0 ? -1 : c > 0), 4);
    } else if (sym == "abs") { need(1); const long long v = sext(args[0], 4); ret = mask(static_cast<std::uint64_t>(v < 0 ? -v : v), 4); }
    else if (sym == "exit") { need(1); finish(static_cast<int>(sext(args[0], 4))); }
    else if (sym == "abort") { std::fflush(stdout); throw Stop{134, std::string(), false}; }
    else if (sym == "atexit") { need(1); exits.push_back(std::make_pair(args[0], 0ULL)); ret = 0; }
    else if (sym == "__cxa_atexit") { need(2); exits.push_back(std::make_pair(args[0], args[1] | (1ULL << 63))); ret = 0; }
    else if (sym == "__cxa_thread_atexit") { need(2); threadExits.push_back(std::make_pair(args[0], args[1] | (1ULL << 63))); ret = 0; }
    else if (sym == "fflush") ret = 0;
    else if (sym == "__cxa_pure_virtual") refuse("a pure virtual function called (std::terminate)");
    else if (sym == "__cxa_guard_acquire") { need(1); ret = load(args[0], 1) == 0 ? 1 : 0; }
    else if (sym == "__cxa_guard_release") { need(1); store(args[0], 1, 1); ret = 0; }
    else if (sym == "__cxa_guard_abort" || sym == "__cxa_free_exception") ret = 0;
    // Microsoft's guard: 0 unbuilt, -1 while the header lets this pass build, positive (an epoch) once the footer ran.
    else if (sym == "_Init_thread_header") { need(1); if (load(args[0], 4) == 0) store(args[0], 4, 0xffffffffULL); ret = 0; }
    else if (sym == "_Init_thread_footer") { need(1); store(args[0], 4, 1); ret = 0; }
    else if (sym == "_Init_thread_abort") { need(1); store(args[0], 4, 0); ret = 0; }
    else if (sym == "__acrt_iob_func") { need(1); if ((args[0] & 0xffffffffULL) > 2) refuse("__acrt_iob_func past stderr"); ret = kFileBase + 16 * (args[0] & 3); }
    else if (sym == "_purecall") refuse("a pure virtual function called (_purecall)");
    else if (sym == "__cxa_allocate_exception") { need(1); ret = allocate(args[0]); }
    else if (sym == "__cxa_throw") {
        need(3); const Exc e = {args[0], args[1], args[2], args[0], 0, false};
        excs.push_back(e);
        raise(excs.size() - 1, true);
    } else if (sym == "_CxxThrowException") {     // (object, ThrowInfo); (0, 0) rethrows the innermost exception caught
        need(2);
        if (args[0] == 0 && args[1] == 0) {
            if (msCatches.empty()) refuse("exceptions: a rethrow with no exception caught (std::terminate)");
            excs[msCatches.back().exc].rethrown = true;
            msThrow(msCatches.back().exc);
        } else {
            const Exc e = {args[0], args[1], load(args[1] + 8, 8), args[0], 0, false};
            excs.push_back(e);
            excKeep.resize(excs.size(), 0);
            excKeep.back() = keep_;
            const Frame &top = frames.back();
            const long long end = top.base + img.functions[static_cast<std::size_t>(top.func)].frameBytes + top.extra;
            if (end > keep_) keep_ = end;
            msThrow(excs.size() - 1);
        }
    } else if (sym == "__cxa_bad_cast") throwRuntime("St8bad_cast");
    else if (sym == "__cxa_call_unexpected") { need(1); unexpected(exception(args[0])); }
    else if (sym == "__cxa_rethrow") {
        if (caught.empty()) refuse("exceptions: a rethrow with no exception caught (std::terminate)");
        excs[caught.back()].rethrown = true;
        raise(caught.back(), true);
    } else if (sym == "_Unwind_Resume") { need(1); raise(exception(args[0]), false); }
    else if (sym == "__cxa_get_exception_ptr") { need(1); ret = excs[exception(args[0])].adjusted; }
    else if (sym == "__cxa_begin_catch") {
        need(1); const std::size_t e = exception(args[0]);
        excs[e].rethrown = false;
        excs[e].count++;
        if (caught.empty() || caught.back() != e) caught.push_back(e);
        ret = excs[e].adjusted;
    } else if (sym == "__cxa_end_catch") { endCatch(); ret = 0; }
    else if (sym == "fputs") { need(2); const std::string s = cString(args[0]); write(stream(args[1]), s.data(), s.size()); ret = 0; }
    else if (sym == "fputc" || sym == "putc") { need(2); const char c = static_cast<char>(args[0] & 0xff); write(stream(args[1]), &c, 1); ret = args[0] & 0xff; }
    else if (sym == "fwrite") {
        need(4); FILE *to = stream(args[3]);
        if (args[1] * args[2] != 0) write(to, at(args[0], args[1] * args[2]), static_cast<std::size_t>(args[1] * args[2]));
        ret = args[2];
    } else if (sym == "fprintf") { need(2); FILE *to = stream(args[0]); const std::string s = format(args, kinds, 2); write(to, s.data(), s.size()); ret = s.size(); }
    else if (sym == "close") {
        need(1); if (mask(args[0], 4) != 2) refuse("close of a descriptor other than stderr's");
        std::fflush(stderr); stderrClosed = true; ret = 0;
    } else if (sym == "getpid") ret = 4242;
    else if (sym == "atoi" || sym == "atol" || sym == "atoll") {
        need(1); const long long v = std::strtoll(cString(args[0]).c_str(), nullptr, 10); ret = sym == "atoi" ? mask(static_cast<std::uint64_t>(v), 4) : static_cast<std::uint64_t>(v);
    }
    else if (sym == "_Exit" || sym == "_exit") { need(1); std::fflush(stdout); throw Stop{static_cast<int>(sext(args[0], 4)), std::string(), false}; }
    else if (sym == "_ZSt9terminatev" || sym == "__clang_call_terminate" || sym == "?terminate@@YAXXZ" || sym == "terminate") terminate("std::terminate called");
    else if (sym == "GetCurrentProcessId") ret = 4242;
    else if (sym == "RtlCaptureContext") {     // the caller's Rsp, and a Rip inside its function's VM address (no other register)
        need(1); std::memset(at(args[0], 1232), 0, 1232);
        store(args[0] + 48, 4, 0x10000B); store(args[0] + 152, 8, static_cast<std::uint64_t>(frames.back().base));
        store(args[0] + 248, 8, funcAddress(frames.back().func) + 4);
    } else if (sym == "RtlLookupFunctionEntry") {     // the VM's own table: a function spans its 16 bytes from kFuncBase
        need(3); const int f = funcIndex(args[0] & ~15ULL, img.functions.size());
        ret = 0;
        if (f >= 0 && img.functions[static_cast<std::size_t>(f)].defined) {
            ret = allocate(12);
            store(ret, 4, 16ULL * static_cast<unsigned>(f)); store(ret + 4, 4, 16ULL * static_cast<unsigned>(f) + 16); store(ret + 8, 4, 0);
            if (args[1] != 0) store(args[1], 8, kFuncBase);
        }
    }
    else if (sym == "__uncaught_exception" || sym == "__uncaught_exceptions" || sym == "_ZSt18uncaught_exceptionv") {
        if (!excs.empty()) refuse(sym + " once an exception has been thrown");     // none in flight before the first
        ret = 0;
    }
    else if (sym == "SwitchToThread") ret = 0;
    else if (sym == "GetSystemTimePreciseAsFileTime") {     // 100 ns ticks since 1601
        need(1); store(args[0], 8, static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count() / 100) + 116444736000000000ULL); ret = 0;
    } else if (sym == "Sleep") {     // the milliseconds asked, waited out on the host's monotonic clock
        need(1); const std::uint64_t ms = mask(args[0], 4);
        if (ms > 10000) refuse("Sleep past 10 seconds");
        std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now();     // +=: a call's + a duration is replayed
        until += std::chrono::nanoseconds(static_cast<long long>(ms) * 1000000LL);
        while (std::chrono::steady_clock::now() < until) {}
        ret = 0;
    }
    else if (sym == "QueryPerformanceFrequency") { need(1); store(args[0], 8, 10000000ULL); ret = 1; }     // 100 ns ticks
    else if (sym == "QueryPerformanceCounter") {
        need(1); store(args[0], 8, static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count() / 100)); ret = 1;
    }
    // vcruntime's __std_exception_data {const char *what; bool doFree}: a what() the source owns is copied, else shared.
    else if (sym == "__std_exception_copy") {
        need(2); const std::uint64_t what = load(args[0], 8);
        if (load(args[0] + 8, 1) == 0 || what == 0) { store(args[1], 8, what); store(args[1] + 8, 1, 0); }
        else {
            const std::string s = cString(what);
            const std::uint64_t copy = allocate(s.size() + 1);
            std::memmove(at(copy, s.size() + 1), s.c_str(), s.size() + 1);
            store(args[1], 8, copy); store(args[1] + 8, 1, 1);
        }
        ret = 0;
    } else if (sym == "__std_exception_destroy") { need(1); store(args[0], 8, 0); store(args[0] + 8, 1, 0); ret = 0; }
    else if (msRtti(sym, args, ret)) {}
    else if (sym == "__tlregdtor") { need(1); threadExits.push_back(std::make_pair(args[0], 0ULL)); ret = 0; }     // Microsoft's, no argument
    else if (sym == "?set_new_handler@std@@YAP6AXXZP6AXXZ@Z") { need(1); ret = newHandler; newHandler = args[0]; }
    else if (sym == "_ZSt13set_terminatePFvvE" || sym == "set_terminate") { need(1); ret = terminateHandler; terminateHandler = args[0]; }
    else if (sym == "_ZSt14set_unexpectedPFvvE") { need(1); ret = unexpectedHandler; unexpectedHandler = args[0]; }
    else if (sym == "_ZSt15set_new_handlerPFvvE") { need(1); ret = newHandler; newHandler = args[0]; }
    else if (sym == "_ZSt15get_new_handlerv" || sym == "?get_new_handler@std@@YAP6AXXZXZ") ret = newHandler;
    else if (sym == "_ZSt13get_terminatev") ret = terminateHandler;
    else if (sym == "labs" || sym == "llabs") { need(1); const long long v = sext(args[0], kinds[0].w); ret = mask(static_cast<std::uint64_t>(v < 0 ? -v : v), kinds[0].w); }
    else if (sym == "trunc" || sym == "sqrt" || sym == "round" || sym == "floor" || sym == "ceil" || sym == "fabs" || sym == "log10" || sym == "log") {
        need(1); if (kinds[0].fl != 8) refuse(sym + " of a value not a double");
        const double d = asD(args[0]);
        ret = ofD(sym == "trunc" ? std::trunc(d) : sym == "sqrt" ? std::sqrt(d) : sym == "round" ? std::round(d) : sym == "floor" ? std::floor(d)
                  : sym == "ceil" ? std::ceil(d) : sym == "log10" ? std::log10(d) : sym == "log" ? std::log(d) : std::fabs(d));
    } else if (sym == "_ZnwmRKSt9nothrow_t" || sym == "_ZnamRKSt9nothrow_t" || sym == "??2@YAPEAX_KAEBUnothrow_t@std@@@Z" || sym == "??_U@YAPEAX_KAEBUnothrow_t@std@@@Z") {
        need(1);
        while (!fits(args[0]) && newHandler != 0) {     // [new.delete.single]/7: the handler, until it clears itself
            const int h = funcIndex(newHandler, img.functions.size());
            if (h < 0) trap("a new_handler that is not a function");
            std::size_t thrown = 0;
            if (escapes(h, thrown, nullptr, nullptr)) refuse("a new_handler that throws, under a nothrow new");
        }
        ret = fits(args[0]) ? allocate(args[0]) : 0;
    }
    else if (sym == "sched_yield") ret = 0;
    else if (sym == "_ZNSt9exceptionD1Ev" || sym == "_ZNSt9exceptionD2Ev" || sym == "_ZNSt9exceptionD0Ev") ret = 0;
    else if (sym == "_ZNSt8bad_castD1Ev" || sym == "_ZNSt8bad_castD2Ev" || sym == "_ZNSt8bad_castD0Ev") ret = 0;
    else if (sym == "_ZNSt13bad_exceptionD1Ev" || sym == "_ZNSt13bad_exceptionD2Ev" || sym == "_ZNSt13bad_exceptionD0Ev") ret = 0;
    else if (sym == "_ZNSt9bad_allocD1Ev" || sym == "_ZNSt9bad_allocD2Ev" || sym == "_ZNSt9bad_allocD0Ev") ret = 0;
    else if (sym == "_ZNSt20bad_array_new_lengthD1Ev" || sym == "_ZNSt20bad_array_new_lengthD2Ev" || sym == "_ZNSt20bad_array_new_lengthD0Ev") ret = 0;
    else if (whatOf(sym) < 5) {     // libstdc++'s answers
        static const char *const what[] = {"std::exception", "std::bad_cast", "std::bad_exception", "std::bad_alloc", "std::bad_array_new_length"};
        const std::size_t which = whatOf(sym);
        if (whatAt.empty()) whatAt.assign(5, 0);
        std::uint64_t &held = whatAt[which];
        if (held == 0) { held = allocate(32); std::memcpy(at(held, std::strlen(what[which]) + 1), what[which], std::strlen(what[which]) + 1); }
        ret = held;
    } else if (sym == "__errno_location" || sym == "_errno") { if (errnoAt == 0) setErrno(0); ret = errnoAt; }
    else if (sym == "fopen") {     // the host's own file, as the host-built program opens it
        need(2); FILE *f = std::fopen(cString(args[0]).c_str(), cString(args[1]).c_str());
        if (f == nullptr) { setErrno(errno); ret = 0; }
        else { files.push_back(f); ret = kFileBase + 16 * (2 + files.size()); }
    } else if (sym == "fclose") {
        need(1); FILE *f = stream(args[0]);
        if (f == stdin || f == stdout || f == stderr || f == nullptr) refuse("fclose of stdin, stdout or stderr");
        ret = mask(static_cast<std::uint64_t>(std::fclose(f)), 4);
        files[(args[0] - kFileBase) / 16 - 3] = nullptr;
    } else if (sym == "fgets") {
        need(3); const long long n = sext(args[1], 4);
        if (n <= 0) refuse("fgets of no room");
        std::vector<char> buf(static_cast<std::size_t>(n), 0);
        if (std::fgets(buf.data(), static_cast<int>(n), stream(args[2])) == nullptr) ret = 0;
        else { const std::size_t len = std::strlen(buf.data()) + 1; std::memcpy(at(args[0], len), buf.data(), len); ret = args[0]; }
    } else if (sym == "fgetc" || sym == "getc") { need(1); ret = mask(static_cast<std::uint64_t>(std::fgetc(stream(args[0]))), 4); }
    else if (sym == "ungetc") { need(2); ret = mask(static_cast<std::uint64_t>(std::ungetc(static_cast<int>(sext(args[0], 4)), stream(args[1]))), 4); }
    else if (sym == "strtoll" || sym == "strtoull") {
        need(3); const std::string s = cString(args[0]);
        char *end = nullptr;
        const int base = static_cast<int>(sext(args[2], 4));
        errno = 0;
        ret = sym == "strtoll" ? static_cast<std::uint64_t>(std::strtoll(s.c_str(), &end, base)) : std::strtoull(s.c_str(), &end, base);
        if (errno != 0) setErrno(errno);
        if (args[1] != 0) store(args[1], 8, args[0] + static_cast<std::uint64_t>(end - s.c_str()));
    } else if (sym == "strtold") {     // the host's own x87 parse; with none, refused where the host's answer may not be x87's
        need(2); const std::string s = cString(args[0]);
        char *end = nullptr;
        errno = 0;
        const long double v = std::strtold(s.c_str(), &end);
        if (!hostX87()) refuse("strtold on a host with no x87 long double");
        if (errno != 0) setErrno(errno);
        ret = newLong(v);
        if (args[1] != 0) store(args[1], 8, args[0] + static_cast<std::uint64_t>(end - s.c_str()));
    } else if (sym == "pow" || sym == "fmod") {
        need(2); if (kinds[0].fl != 8 || kinds[1].fl != 8) refuse(sym + " of a value not a double");
        ret = ofD(sym == "pow" ? std::pow(asD(args[0]), asD(args[1])) : std::fmod(asD(args[0]), asD(args[1])));
    } else if (sym == "feof") { need(1); ret = std::feof(stream(args[0])) != 0; }
    else if (sym == "fread") {
        need(4); const std::uint64_t n = args[1] * args[2];
        std::vector<char> buf(static_cast<std::size_t>(n) + 1);
        ret = args[1] == 0 ? 0 : std::fread(buf.data(), static_cast<std::size_t>(args[1]), static_cast<std::size_t>(args[2]), stream(args[3]));
        if (ret * args[1] != 0) std::memcpy(at(args[0], ret * args[1]), buf.data(), static_cast<std::size_t>(ret * args[1]));
    } else if (sym == "remove") { need(1); const int r = std::remove(cString(args[0]).c_str()); if (r != 0) setErrno(errno); ret = mask(static_cast<std::uint64_t>(r), 4); }
    else if (sym == "sscanf") { need(2); std::size_t pos = 0; ret = mask(static_cast<std::uint64_t>(scan(cString(args[0]), args, 2, pos)), 4); }
    else if (sym == "fscanf") { need(2); ret = mask(static_cast<std::uint64_t>(scanFile(stream(args[0]), args, 2)), 4); }
    else if (sym == "scanf") { need(1); ret = mask(static_cast<std::uint64_t>(scanFile(stdin, args, 1)), 4); }
    else if (sym == "gets") {     // a line of stdin, its newline dropped; null at the end with nothing read
        need(1); std::string s;
        int c = std::fgetc(stdin);
        for (; c != EOF && c != '\n'; c = std::fgetc(stdin)) s += static_cast<char>(c);
        if (c == EOF && s.empty()) ret = 0;
        else { std::memcpy(at(args[0], s.size() + 1), s.c_str(), s.size() + 1); ret = args[0]; }
    } else if (sym == "vsnprintf") {     // the va_list's words as '...' would have passed them, a double's bits as a word
        need(4);
        std::vector<std::uint64_t> va(args.begin(), args.begin() + 3);
        std::vector<ArgKind> vk(kinds.begin(), kinds.begin() + 3);
        ArgKind word = ArgKind(); word.w = 8; word.fl = 8;
        const std::uint64_t p = img.vaListArray ? load(args[3], 8) : args[3];     // Microsoft's va_list is the words' address
        for (std::uint64_t n = 0; n < 64 && p + 8 * n + 8 <= static_cast<std::uint64_t>(kMemory); n++) { va.push_back(load(p + 8 * n, 8)); vk.push_back(word); }
        const std::string s = format(va, vk, 3);
        if (args[1] != 0) {
            const std::uint64_t n = s.size() < args[1] ? s.size() : args[1] - 1;
            if (n != 0) std::memcpy(at(args[0], n), s.data(), static_cast<std::size_t>(n));
            store(args[0] + n, 1, 0);
        }
        ret = s.size();
    } else if (sym == "clock_gettime") {     // the host's clocks: CLOCK_REALTIME, and CLOCK_MONOTONIC as Linux or macOS numbers it
        need(2); const long long id = sext(args[0], 4);
        if (id != 0 && id != 1 && id != 6) refuse("clock_gettime of a clock other than the real-time or the monotonic");
        const long long ns = id == 0 ? std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count()
                                     : std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        store(args[1], 8, static_cast<std::uint64_t>(ns / 1000000000LL));
        store(args[1] + 8, 8, static_cast<std::uint64_t>(ns % 1000000000LL));
        ret = 0;
    } else if (sym == "nanosleep") {     // the time asked, waited out on the host's monotonic clock; nothing left over
        need(1); const long long ns = static_cast<long long>(load(args[0], 8)) * 1000000000LL + static_cast<long long>(load(args[0] + 8, 8));
        if (ns < 0 || ns > 10000000000LL) refuse("nanosleep of a time outside 0 to 10 seconds");
        std::chrono::steady_clock::time_point until = std::chrono::steady_clock::now();
        until += std::chrono::nanoseconds(ns);
        while (std::chrono::steady_clock::now() < until) {}
        if (args.size() > 1 && args[1] != 0) { store(args[1], 8, 0); store(args[1] + 8, 8, 0); }
        ret = 0;
    }
    else if (sym == "__dynamic_cast") { need(3); ret = dynamicCast(args[0], args[2]); }
    else if (ctype(sym, args, ret)) {}
    else if (posix(sym, args, ret)) {}
    else if (threads(sym, args, ret)) {}
    else return false;
    return true;
}

// A polymorphic object's locator, the word in front of its vftable (Translator::layLocators); one the VM did not lay refused.
std::uint64_t Machine::msLocator(std::uint64_t obj) {
    const std::uint64_t loc = load(load(obj, 8) - 8, 8);
    for (const std::pair<std::string, std::uint64_t> &s : img.stubs) if (s.second == loc && s.first.compare(0, 5, "??_R4") == 0) return loc;
    refuse("Microsoft RTTI: a vftable with no locator the VM laid");
}

// Microsoft RTTI over the VM's locators and descriptors (a descriptor is a type_info: its _Data at +8, the decorated name
// at +16). Single inheritance only, as the generators lay it: every subobject with a vfptr starts the complete object.
bool Machine::msRtti(const std::string &sym, const std::vector<std::uint64_t> &args, std::uint64_t &ret) {
    auto need = [&](std::size_t n) { if (args.size() < n) refuse("a call to '" + sym + "' with too few arguments"); };
    if (sym == "__RTtypeid") {
        need(1); if (args[0] == 0) refuse("typeid of a null pointer (std::bad_typeid)");
        ret = load(msLocator(args[0]), 8);
    } else if (sym == "__RTCastToVoid") {
        need(1); ret = args[0];
        if (args[0] != 0) msLocator(args[0]);
    }
    else if (sym == "__RTDynamicCast") {     // (object, vfdelta, source, target, isReference)
        need(5); ret = 0;
        if (args[0] == 0) return true;
        if (mask(args[1], 4) != 0) refuse("__RTDynamicCast with a vfptr not at the subobject's start");
        for (std::uint64_t c = load(msLocator(args[0]) + 8, 8); load(c, 8) != 0 && ret == 0; c += 8) if (load(c, 8) == args[3]) ret = args[0];
        if (ret == 0 && mask(args[4], 4) != 0) refuse("a dynamic_cast to a reference that fails (std::bad_cast)");
    } else if (sym == "__std_type_info_compare") {
        need(2); ret = args[0] == args[1] ? 0 : mask(static_cast<std::uint64_t>(static_cast<long long>(std::strcmp(cString(args[0] + 9).c_str(), cString(args[1] + 9).c_str()))), 4);
    } else if (sym == "__std_type_info_hash") {     // FNV-1a over the decorated name past its dot
        need(1); std::uint64_t h = 14695981039346656037ULL;
        for (const char c : cString(args[0] + 9)) { h ^= static_cast<unsigned char>(c); h *= 1099511628211ULL; }
        ret = h;
    } else if (sym == "__std_type_info_name") {     // undecorated as cl's runtime has it, cached in _Data's first word
        need(1);
        if (load(args[0], 8) != 0) { ret = load(args[0], 8); return true; }
        static const char *const builtin[][2] = {{".C", "signed char"}, {".D", "char"}, {".E", "unsigned char"}, {".F", "short"},
            {".G", "unsigned short"}, {".H", "int"}, {".I", "unsigned int"}, {".J", "long"}, {".K", "unsigned long"}, {".M", "float"},
            {".N", "double"}, {".O", "long double"}, {".X", "void"}, {"._N", "bool"}, {"._J", "__int64"}, {"._K", "unsigned __int64"}, {"._W", "wchar_t"}};
        const std::string dec = cString(args[0] + 8);
        std::string out;
        for (std::size_t n = 0; n < sizeof builtin / sizeof builtin[0]; n++) if (dec == builtin[n][0]) out = builtin[n][1];
        const std::size_t pos = dec.find('@');
        if (out.empty() && dec.size() > 6 && (dec.compare(0, 4, ".?AU") == 0 || dec.compare(0, 4, ".?AV") == 0) && pos + 2 == dec.size() && dec.compare(pos, 2, "@@") == 0)
            out = std::string(dec[3] == 'U' ? "struct " : "class ") + dec.substr(4, pos - 4);
        if (out.empty()) refuse("type_info::name() of '" + dec + "', which the VM does not undecorate");
        ret = allocate(out.size() + 1);
        std::memmove(at(ret, out.size() + 1), out.c_str(), out.size() + 1);
        store(args[0], 8, ret);
    } else return false;
    return true;
}

// pthreads on one thread: a created thread runs to its end inside pthread_create, as a join at once would have it, with
// its thread_locals fresh from the image and its own exit handlers; a mutex locked while held would wait for ever there.
bool Machine::threads(const std::string &sym, const std::vector<std::uint64_t> &args, std::uint64_t &ret) {
    auto need = [&](std::size_t n) { if (args.size() < n) refuse("a call to '" + sym + "' with too few arguments"); };
    std::size_t k = 0;
    const bool srw = sym == "AcquireSRWLockExclusive" || sym == "ReleaseSRWLockExclusive" || sym == "TryAcquireSRWLockExclusive";
    if (sym.compare(0, 14, "pthread_mutex_") == 0 || srw) { need(1); while (k < mutexesHeld.size() && mutexesHeld[k] != args[0]) k++; }
    const bool locked = k < mutexesHeld.size();
    if (sym == "pthread_mutex_init" || sym == "pthread_mutex_destroy" || sym == "pthread_mutex_unlock" || sym == "ReleaseSRWLockExclusive") { if (locked) mutexesHeld.erase(mutexesHeld.begin() + static_cast<long>(k)); ret = 0; }
    else if (sym == "pthread_mutex_lock" || sym == "AcquireSRWLockExclusive") { if (locked) refuse("a mutex locked while it is held (the VM is one thread)"); mutexesHeld.push_back(args[0]); ret = 0; }
    else if (sym == "pthread_mutex_trylock") { if (!locked) mutexesHeld.push_back(args[0]); ret = locked ? 16 : 0; }     // EBUSY on Linux and macOS
    else if (sym == "TryAcquireSRWLockExclusive") { if (!locked) mutexesHeld.push_back(args[0]); ret = locked ? 0 : 1; }
    else if (sym == "GetActiveProcessorCount") ret = 1;     // the VM is one thread
    else if (sym == "WaitForSingleObject") ret = 0;     // a thread ran to its end inside CreateThread
    else if (sym == "CloseHandle") ret = 1;
    else if (sym == "pthread_attr_init" || sym == "pthread_attr_setstacksize" || sym == "pthread_attr_destroy" || sym == "pthread_detach") ret = 0;
    else if (sym == "pthread_self") ret = self;
    else if (sym == "pthread_create" || sym == "CreateThread") {     // CreateThread's start and parameter sit where pthread's do
        need(4); if (img.threadLocals && img.tls.empty()) refuse("pthread_create where a thread_local has no place the VM knows");
        const int f = funcIndex(args[2], img.functions.size());
        if (f < 0) trap("a thread's start that is not a function");
        const std::uint64_t id = 2 + ended.size(), had = self;
        ended.push_back(std::make_pair(id, 0ULL));
        const std::size_t slot = ended.size() - 1;
        long long lo = 0, hi = 0;     // the thread's copy of the span main's thread_locals take, fresh from the image
        for (const std::pair<long long, long long> &t : img.tls) {
            if (lo == 0 || t.first < lo) lo = t.first;
            if (t.first + t.second > hi) hi = t.first + t.second;
        }
        const long long shiftHad = tlsShift;
        if (hi > lo) {
            const std::uint64_t copy = allocate(static_cast<std::uint64_t>(hi - lo));
            std::memcpy(at(copy, static_cast<std::uint64_t>(hi - lo)), &img.data[static_cast<std::size_t>(lo - kDataBase)], static_cast<std::size_t>(hi - lo));
            tlsShift = static_cast<long long>(copy) - lo;
        }
        std::vector<std::pair<std::uint64_t, std::uint64_t> > creatorExits;
        creatorExits.swap(threadExits);
        self = id;
        std::size_t thrown = 0;
        std::uint64_t r = 0;
        if (escapes(f, thrown, &args[3], &r)) terminate("an exception out of a thread's start");
        while (!threadExits.empty()) {     // [basic.start.term]/1: the thread's own thread_locals, last made first gone
            const std::pair<std::uint64_t, std::uint64_t> e = threadExits.back();
            threadExits.pop_back();
            const int handler = funcIndex(e.first, img.functions.size());
            if (handler < 0) trap("an exit handler that is not a function");
            const std::uint64_t a = e.second & ~(1ULL << 63);
            if (escapes(handler, thrown, (e.second >> 63) != 0 ? &a : nullptr, nullptr)) terminate("an exception out of a thread_local's destructor");
        }
        threadExits.swap(creatorExits);
        tlsShift = shiftHad;
        self = had;
        ended[slot].second = r;
        if (sym == "CreateThread") { if (args.size() > 5 && args[5] != 0) store(args[5], 4, id); ret = id; }     // the handle is the id
        else { store(args[0], 8, id); ret = 0; }
    } else if (sym == "pthread_join") {
        need(1); std::size_t n = 0;
        while (n < ended.size() && ended[n].first != args[0]) n++;
        if (n == ended.size()) refuse("pthread_join of a thread pthread_create did not make");
        if (args.size() > 1 && args[1] != 0) store(args[1], 8, ended[n].second);
        ret = 0;
    } else return false;
    return true;
}

void Machine::finish(int status) {
    while (!exits.empty() || !threadExits.empty()) {     // the main thread's thread_locals go first, as glibc's exit runs them
        std::vector<std::pair<std::uint64_t, std::uint64_t> > &from = threadExits.empty() ? exits : threadExits;
        const std::pair<std::uint64_t, std::uint64_t> e = from.back();
        from.pop_back();
        const int handler = funcIndex(e.first, img.functions.size());
        if (handler < 0) trap("an exit handler that is not a function");
        std::vector<std::uint64_t> a;
        std::vector<ArgKind> k;
        if ((e.second >> 63) != 0) { a.push_back(e.second & ~(1ULL << 63)); ArgKind ak = ArgKind(); ak.w = 8; k.push_back(ak); }
        frames.clear();
        execute(handler, a, k);
    }
    std::fflush(stdout);
    throw Stop{status, std::string(), false};
}

std::uint64_t Machine::execute(int func, const std::vector<std::uint64_t> &args, const std::vector<ArgKind> &kinds) {
    const std::size_t depth = frames.size(), outerFloor = floor_;
    std::uint64_t last = 0;
    floor_ = depth;
    call(func, args, kinds, 0);
    // The running frame is looked up again only after an instruction that may push, pop or move frames (`fresh` false).
    Frame *frp = nullptr;
    const VFunc *fp = nullptr;
    long long size = 0;
    bool fresh = false;
    while (frames.size() > depth) {
        if (!fresh) {
            frp = &frames.back();
            fp = &img.functions[static_cast<std::size_t>(frp->func)];
            size = static_cast<long long>(fp->code.size());
            fresh = true;
        }
        Frame &fr = *frp;
        const VFunc &f = *fp;
        if (fr.pc < 0 || fr.pc >= size) trap("control fell off the end of '" + f.symbol + "'");
        if (++steps > kMaxSteps) refuse(capReason());
        const VInst &i = f.code[static_cast<std::size_t>(fr.pc++)];
        std::vector<std::uint64_t> &r = fr.regs;
        switch (i.op) {
        case VOp::TlsConst: r[i.a] = static_cast<std::uint64_t>(i.imm + tlsShift); break;
        case VOp::Const:
            if (i.fl == 16) {
                const std::pair<std::uint64_t, unsigned> &k = img.longs[static_cast<std::size_t>(i.imm)];
                long double v = 0;
                if (!fromX87(k.first, k.second, v)) refuse("a long double a double cannot hold, on a host with no x87 long double");
                r[i.a] = newLong(v);
                break;
            }
            r[i.a] = i.w == 8 ? static_cast<std::uint64_t>(i.imm) : mask(static_cast<std::uint64_t>(i.imm), i.w); break;
        case VOp::FrameAddr: r[i.a] = static_cast<std::uint64_t>(fr.base + i.imm); break;
        case VOp::Load: {
            if (i.fl == 16) {
                long double v = 0;
                if (!fromX87(load(r[i.b], 8), static_cast<unsigned>(load(r[i.b] + 8, 2)), v))
                    refuse("a long double a double cannot hold, on a host with no x87 long double");
                r[i.a] = newLong(v);
                break;
            }
            const std::uint64_t v = load(r[i.b], i.w);
            if (i.fl == 4) { float x; std::uint32_t b = static_cast<std::uint32_t>(v); std::memcpy(&x, &b, 4); r[i.a] = ofD(x); }
            else r[i.a] = v;
            break;
        }
        case VOp::Store:
            if (i.fl == 4) { const float x = static_cast<float>(asD(r[i.b])); std::uint32_t b; std::memcpy(&b, &x, 4); store(r[i.a], 4, b); }
            else if (i.fl == 16) {     // fstpt's ten bytes; the padding is left as it was
                std::uint64_t s = 0;
                unsigned se = 0;
                toX87(asLong(r[i.b]), s, se);
                store(r[i.a], 8, s);
                store(r[i.a] + 8, 2, se);
            } else store(r[i.a], i.w, r[i.b]);
            break;
        case VOp::Memcpy: {
            const std::uint64_t n = static_cast<std::uint64_t>(i.imm);
            if (n != 0) std::memmove(at(r[i.a], n), at(r[i.b], n), static_cast<std::size_t>(n));
            break;
        }
        case VOp::Memset: { const std::uint64_t n = static_cast<std::uint64_t>(i.imm); if (n != 0) std::memset(at(r[i.a], n), 0, static_cast<std::size_t>(n)); break; }
        case VOp::Copy: r[i.a] = r[i.b]; break;
        case VOp::AddImm: r[i.a] = mask(r[i.b] + static_cast<std::uint64_t>(i.imm), i.w); break;
        case VOp::Bin: {
            const std::uint64_t a = mask(r[i.b], i.w), b = mask(r[i.c], i.w);
            const long long sa = sext(a, i.w), sb = sext(b, i.w);
            const int bits = 8 * i.w;
            std::uint64_t v = 0;
            switch (static_cast<ir::Op>(i.op2)) {
            case ir::Op::Add: v = a + b; break;
            case ir::Op::Sub: v = a - b; break;
            case ir::Op::Mul: v = a * b; break;
            case ir::Op::SDiv: case ir::Op::SRem:
                if (sb == 0) trap("a division by zero");
                if (sb == -1) v = static_cast<ir::Op>(i.op2) == ir::Op::SDiv ? 0 - a : 0;
                else v = static_cast<std::uint64_t>(static_cast<ir::Op>(i.op2) == ir::Op::SDiv ? sa / sb : sa % sb);
                break;
            case ir::Op::UDiv: if (b == 0) trap("a division by zero"); v = a / b; break;
            case ir::Op::URem: if (b == 0) trap("a division by zero"); v = a % b; break;
            case ir::Op::And: v = a & b; break;
            case ir::Op::Or: v = a | b; break;
            case ir::Op::Xor: v = a ^ b; break;
            case ir::Op::Shl: v = b >= static_cast<std::uint64_t>(bits) ? 0 : a << b; break;
            case ir::Op::LShr: v = b >= static_cast<std::uint64_t>(bits) ? 0 : a >> b; break;
            case ir::Op::AShr: v = static_cast<std::uint64_t>(b >= static_cast<std::uint64_t>(bits) ? (sa < 0 ? -1 : 0) : sa >> b); break;
            case ir::Op::UMulH: v = i.w == 8 ? mulHigh(a, b) : (a * b) >> bits; break;
            case ir::Op::SMulH:
                if (i.w == 8) {
                    std::uint64_t h = mulHigh(a, b);
                    if (sa < 0) h -= b;
                    if (sb < 0) h -= a;
                    v = h;
                } else v = static_cast<std::uint64_t>((sa * sb) >> bits);
                break;
            default: refuse("an integer operation the VM lacks");
            }
            r[i.a] = mask(v, i.w);
            break;
        }
        case VOp::Neg: r[i.a] = mask(0 - r[i.b], i.w); break;
        case VOp::Not: r[i.a] = mask(~r[i.b], i.w); break;
        case VOp::ICmp: {
            const std::uint64_t a = mask(r[i.b], i.w), b = mask(r[i.c], i.w);
            const long long sa = sext(a, i.w), sb = sext(b, i.w);
            bool v = false;
            switch (static_cast<ir::Cmp>(i.op2)) {
            case ir::Cmp::Eq: v = a == b; break;
            case ir::Cmp::Ne: v = a != b; break;
            case ir::Cmp::Slt: v = sa < sb; break;
            case ir::Cmp::Sle: v = sa <= sb; break;
            case ir::Cmp::Sgt: v = sa > sb; break;
            case ir::Cmp::Sge: v = sa >= sb; break;
            case ir::Cmp::Ult: v = a < b; break;
            case ir::Cmp::Ule: v = a <= b; break;
            case ir::Cmp::Ugt: v = a > b; break;
            case ir::Cmp::Uge: v = a >= b; break;
            default: refuse("an integer comparison the VM lacks");
            }
            r[i.a] = v;
            break;
        }
        case VOp::FBin: {
            if (i.fl == 16) { r[i.a] = longBin(asLong(r[i.b]), asLong(r[i.c]), static_cast<ir::Op>(i.op2)); break; }
            const double a = asD(r[i.b]), b = asD(r[i.c]);
            double v = 0;
            switch (static_cast<ir::Op>(i.op2)) {
            case ir::Op::FAdd: v = a + b; break;
            case ir::Op::FSub: v = a - b; break;
            case ir::Op::FMul: v = a * b; break;
            default: v = a / b; break;
            }
            r[i.a] = ofD(i.fl == 4 ? static_cast<double>(static_cast<float>(v)) : v);
            break;
        }
        case VOp::FNeg: r[i.a] = i.fl == 16 ? newLong(-asLong(r[i.b])) : ofD(-asD(r[i.b])); break;
        case VOp::FCmp: {
            const long double a = i.fl == 16 ? asLong(r[i.b]) : asD(r[i.b]), b = i.fl == 16 ? asLong(r[i.c]) : asD(r[i.c]);
            bool v = false;
            switch (static_cast<ir::Cmp>(i.op2)) {
            case ir::Cmp::Oeq: v = a == b; break;
            case ir::Cmp::Olt: v = a < b; break;
            case ir::Cmp::Ole: v = a <= b; break;
            case ir::Cmp::Ogt: v = a > b; break;
            case ir::Cmp::Oge: v = a >= b; break;
            case ir::Cmp::Une: v = !(a == b); break;
            default: refuse("a float comparison the VM lacks");
            }
            r[i.a] = v;
            break;
        }
        case VOp::Trunc: r[i.a] = mask(r[i.b], i.w); break;
        case VOp::SExt: r[i.a] = mask(static_cast<std::uint64_t>(sext(r[i.b], i.w)), i.w2); break;
        case VOp::FToI: {
            const long double d = i.fl == 16 ? asLong(r[i.b]) : asD(r[i.b]);
            if (d != d || d >= 18446744073709551616.0L || d <= -9223372036854775808.0L) trap("a float out of an integer's range");
            r[i.a] = mask(i.sgn || d < 0 ? static_cast<std::uint64_t>(static_cast<long long>(d)) : static_cast<std::uint64_t>(d), i.w);
            break;
        }
        case VOp::IToF: {
            if (i.fl == 16) {
                const long double x = i.sgn ? static_cast<long double>(sext(r[i.b], i.w)) : static_cast<long double>(mask(r[i.b], i.w));
                if (!hostX87() && !(i.sgn ? x < 9223372036854775808.0L && static_cast<long long>(x) == sext(r[i.b], i.w)
                                          : x < 18446744073709551616.0L && static_cast<std::uint64_t>(x) == mask(r[i.b], i.w)))
                    refuse("a long double a double cannot hold, on a host with no x87 long double");
                r[i.a] = newLong(x);
                break;
            }
            const double d = i.sgn ? static_cast<double>(sext(r[i.b], i.w)) : static_cast<double>(mask(r[i.b], i.w));
            r[i.a] = ofD(i.fl == 4 ? static_cast<double>(static_cast<float>(d)) : d);
            break;
        }
        case VOp::FTrunc:     // between float, double and long double: `w` the source's width, `fl` the result's
            if (i.fl == 16) r[i.a] = i.w == 16 ? r[i.b] : newLong(asD(r[i.b]));
            else if (i.w == 16) {
                const long double x = asLong(r[i.b]);
                r[i.a] = ofD(i.fl == 4 ? static_cast<double>(static_cast<float>(x)) : static_cast<double>(x));
            } else r[i.a] = ofD(static_cast<double>(static_cast<float>(asD(r[i.b]))));
            break;
        case VOp::Select: r[i.a] = (r[i.b] & 1) != 0 ? r[i.c] : r[static_cast<std::size_t>(i.imm)]; break;
        case VOp::Edge: case VOp::CondJump: case VOp::Switch: {
            long long e = i.imm;
            if (i.op == VOp::CondJump && (r[i.b] & 1) == 0) e = i.c;
            if (i.op == VOp::Switch) {
                const SwitchTable &t = f.switches[static_cast<std::size_t>(i.imm)];
                const std::uint64_t v = mask(r[i.b], i.w);
                e = t.deflt;
                for (std::size_t n = 0; n < t.values.size(); n++)
                    if (mask(static_cast<std::uint64_t>(t.values[n]), i.w) == v) { e = t.targets[n]; break; }
            }
            edge(fr, f.edges[static_cast<std::size_t>(e)]);
            break;
        }
        case VOp::Call: case VOp::CallInd: {
            fresh = false;
            const CallSite &s = f.calls[static_cast<std::size_t>(i.imm)];
            int callee = s.callee;
            if (i.op == VOp::CallInd) {
                callee = funcIndex(r[i.b], img.functions.size());
                if (callee < 0) trap("a call through a pointer that is no function");
            }
            if (s.once) {
                bool ran = false;
                for (const std::pair<std::uint64_t, int> &t : tlsRan) if (t.first == self && t.second == callee) ran = true;
                if (ran) break;
                tlsRan.push_back(std::make_pair(self, callee));
            }
            std::vector<std::uint64_t> passed;
            if (!argSpare_.empty()) { passed.swap(argSpare_.back()); argSpare_.pop_back(); passed.clear(); }
            for (const ArgKind &k : s.args) {
                std::uint64_t a = r[k.reg];
                if (k.object && k.copyAt >= 0) {
                    const std::uint64_t to = static_cast<std::uint64_t>(fr.base + k.copyAt);
                    std::memmove(at(to, k.size), at(a, k.size), k.size);
                    a = to;
                }
                passed.push_back(a);
            }
            const std::uint64_t hidden = s.sret ? r[f.sretReg] : s.resultAt >= 0 ? static_cast<std::uint64_t>(fr.base + s.resultAt) : 0;
            if (!img.functions[static_cast<std::size_t>(callee)].defined) nativeLongs(img.functions[static_cast<std::size_t>(callee)].symbol, s);
            call(callee, passed, s.args, i.a, hidden);
            if (argSpare_.size() < 64) argSpare_.push_back(std::move(passed));
            break;
        }
        case VOp::Ret: case VOp::RetVoid: {
            fresh = false;
            std::uint64_t v = i.op == VOp::Ret ? r[i.b] : 0;
            if (i.op == VOp::Ret && i.imm > 0) {     // a class by value: its bytes into the caller's slot
                if (fr.hidden == 0) refuse("a class returned where the caller gave no place for it");
                const std::uint64_t n = static_cast<std::uint64_t>(i.imm);
                std::memmove(at(fr.hidden, n), at(v, n), static_cast<std::size_t>(n));
            }
            if (fr.hidden != 0) v = fr.hidden;
            const std::uint32_t into = fr.result;
            popFrame();
            if (frames.size() > depth && into != 0) frames.back().regs[into] = v;
            last = v;
            break;
        }
        case VOp::VaStart: store(r[i.a], 8, static_cast<std::uint64_t>(fr.base + f.frameBytes)); break;
        case VOp::VaArg: {
            const std::uint64_t p = load(r[i.b], 8), v = load(p, i.w);
            if (p >= static_cast<std::uint64_t>(fr.base + f.frameBytes + fr.extra)) refuse("va_arg past the arguments given");
            if (i.fl == 4) refuse("va_arg of a float");
            r[i.a] = v;
            store(r[i.b], 8, p + 8);
            break;
        }
        case VOp::CatchRet: {     // the catch ends, its object destroyed, then the edge out
            fresh = false;
            if (msCatches.empty() || msCatches.back().frame + 1 != frames.size()) refuse("exceptions: a catchret with no catch of its frame begun");
            const MsCatch c = msCatches.back();
            const long long e = i.imm;
            const std::size_t depthNow = frames.size();
            msCatches.pop_back();
            msEnd(c, false);
            if (frames.size() != depthNow) refuse("exceptions: a thrown object's destructor that did not return");
            edge(frames.back(), f.edges[static_cast<std::size_t>(e)]);
            break;
        }
        case VOp::CleanupRet: {     // the cleanup's funclet ends: the exception goes on at the pad it names
            fresh = false;
            if (msFlight.empty()) refuse("exceptions: a cleanupret with no exception unwinding");
            if (i.imm == -2) refuse("exceptions: a cleanupret to a pad the VM did not find");
            const std::size_t e = msFlight.back().first;
            msFlight.pop_back();
            msUnwind(e, frames.size() - 1, i.imm);
            unwound = false;
            break;
        }
        case VOp::Refuse: refuse(f.refusals[static_cast<std::size_t>(i.imm)]);
        case VOp::Trap: trap("an unreachable point was reached in '" + f.symbol + "'");
        }
    }
    floor_ = outerFloor;
    return last;
}

int Machine::run() {
    for (const int init : img.inits) execute(init, std::vector<std::uint64_t>(), std::vector<ArgKind>());
    // main(1, {"a.out", 0}): a case that reads argc to defeat folding sees what the host program sees.
    const std::uint64_t name = allocate(8), argv = allocate(16);
    std::memcpy(at(name, 6), "a.out", 6);
    store(argv, 8, name);
    store(argv + 8, 8, 0);
    std::vector<std::uint64_t> args;
    args.push_back(1);
    args.push_back(argv);
    std::vector<ArgKind> kinds(2, ArgKind());
    kinds[0].w = 4; kinds[1].w = 8;
    const std::uint64_t v = execute(img.entry, args, kinds);
    finish(static_cast<int>(sext(v, 4)));
    return 0;
}

}   // namespace

void doubleToX87(double d, std::uint64_t &significand, unsigned &signExp) {
    const unsigned sign = std::signbit(d) ? 0x8000u : 0u;
    if (d == 0) { significand = 0; signExp = sign; return; }
    if (std::isinf(d) || std::isnan(d)) { significand = std::isnan(d) ? 0xC000000000000000ULL : 1ULL << 63; signExp = sign | 0x7fffu; return; }
    int e = 0;
    const double f = std::frexp(std::fabs(d), &e);     // [0.5, 1): its 53 bits fill the significand's top
    significand = static_cast<std::uint64_t>(std::ldexp(f, 64));
    signExp = sign | static_cast<unsigned>(e - 1 + 16383);
}

bool x87ToDouble(std::uint64_t significand, unsigned signExp, double &out) {
    const int e = static_cast<int>(signExp & 0x7fffu);
    if (e == 0x7fff && (significand << 1) != 0) return false;     // a NaN
    out = e == 0x7fff ? HUGE_VAL : std::ldexp(static_cast<double>(significand), (e == 0 ? 1 : e) - 16383 - 63);
    if ((signExp & 0x8000u) != 0) out = -out;
    std::uint64_t s = 0;
    unsigned se = 0;
    doubleToX87(out, s, se);
    return s == significand && se == (signExp & 0xffffu);
}

bool run(const Image &image, int &status, std::string &why) {
    if (!image.refused.empty()) { why = "not run: " + image.refused; return false; }
    if (image.entry < 0) { why = "not run: no 'main' in this unit"; return false; }
    Machine machine(image);
    try {
        machine.run();
    } catch (const Stop &s) {
        std::fflush(stdout);
        if (!s.why.empty()) { why = (s.refused ? "not run: " : "trapped: ") + s.why; return false; }
        status = s.status;
        return true;
    }
    return true;
}

}   // namespace vm
