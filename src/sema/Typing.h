#pragma once

// **Sema's typing of the syntax tree** - M2.10, doc-cxx3/M2-PLAN.md. The typed tree is an arena like the syntax tree's,
// a node per syntax node with the type Sema gives it and, from M3b.0, the record the parser made where it resolved the
// node (M3-IR 3.8); a node outside the subset is typed null with its parts still typed. -check=typed counts them.

#include "Entities.h"
#include "SignatureTable.h"
#include "../Lexer.h"
#include "../syntax/Syntax.h"
#include "../Type.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

class Parser;
class Source;
struct Program;

namespace sema {

struct TypedId {
    std::uint32_t v;
    TypedId() : v(0) {}
    explicit TypedId(std::uint32_t value) : v(value) {}
    bool valid() const { return v != 0; }
};

// **The kinds of thing a node resolves to** (M2.16), one enum for the parser's record and the typed tree's copy, so
// the two cannot drift: Function is a function named as a value, Call one reached by a call, Callee the function on a
// call's callee node, TypeName the class a temporary's callee names, Value a type the parser gave a form naming no entity.
struct ResolutionKind {
    enum What { None, Local, Global, Function, Call, Callee, Member, Enumerator, StaticMember, This, Temporary,
                TypeName, Value };
};

// **The record on the typed tree** (M3b.0, M3-IR 3.8): Parser::Resolved field for field, its types as TypeId handles
// (R6.3), copied by the Typer from the record the parser made where it resolved the node, in the scope it had then.
struct Resolution : ResolutionKind {
    What what;
    TypeId type;            // as declared: a reference keeps its `&`, a function is its function type
    TypeId owner;           // a member's class, a member function's
    std::string symbol;     // a global's, a function's or a static member's linkage name; a local's static name
    int serial;             // a local's serial; a member's offset; 1 for a folded static member
    long long value;        // an enumerator's, a folded static member's
    bool isConst, isThreadLocal;    // a global's
    bool isVolatile;        // a local's, a global's, a static member's: written `volatile` (a data member's is its Member's)
    bool viaWrapper;        // a thread_local's: a use goes through the ABI's wrapper
    bool hasThis;           // a call's: its function type's first parameter is the object's address
    bool indirect;          // a call's: through a value - a pointer or a vtable slot
    int vslot;              // a virtual call's: the vtable slot it reads, -1 for none
    std::string name;       // a global's or a function's lookup name, which its Var is named by
    Resolution() : what(None), serial(-1), value(0), isConst(false), isThreadLocal(false), isVolatile(false), viaWrapper(false), hasThis(false), indirect(false), vslot(-1) {}
};

// A lambda whose captures are scalar locals (M3b.2): its closure, and each capture's member - its offset and type, a
// reference for one by reference - and the `var` of the local it copies or binds, found in the scopes at the lambda.
// `outer` >= 0: the source is the enclosing closure's member at that offset, of type `outerType`, not a local.
struct ClosureCapture { int offset; TypeId type; syntax::NodeId source; int outer; TypeId outerType; std::string copy; TypeId copySig;
                        bool constant; long long value;      // a constant local, no source: its value
                        ClosureCapture() : offset(0), outer(-1), constant(false), value(0) {} };
struct ClosureFacts { TypeId closure; std::vector<ClosureCapture> captures; int thisOffset; TypeId thisType; ClosureFacts() : thisOffset(-1) {} };

// Each element of a braced list an array of a class is built from (M3b.2), Parser::ListBuilt: the `var` node's value
// parts it took (`first` after the written bounds, `count` of them) and how - a trivially copyable object's `bytes`, or
// the constructor by `symbol`, its type with `T *` first, `zeroed` first; the elements past them by `tail`, the default.
struct ListElement {
    std::uint32_t first, count; std::string symbol; TypeId signature; bool bytes, zeroed, defaulted;
    bool braced, list;     // the part is a `{}` node: its values the arguments, or one initializer_list for the constructor's
    ListElement() : first(0), count(0), bytes(false), zeroed(false), defaulted(false), braced(false), list(false) {}
};
struct ListBuilt {
    std::vector<ListElement> elems; std::string tail; TypeId tailSig; bool tailZeroed, tailDefaulted;
    bool members;     // an aggregate local's members of a class with constructors, in the order the parser built them
    std::vector<std::pair<MemberAt, TypedId> > defaults;     // members past the list, their own initialisers
    ListBuilt() : tailZeroed(false), tailDefaulted(false), members(false) {}
    bool recorded() const { return !elems.empty() || !tail.empty(); }
};

// A static local built at run time as guardOnce built it (M3b.2): its guard, whether a throw out of the construction aborts
// it, the constructor that builds it (empty: an initialiser stored), and the destructor's registration - Microsoft's helper.
struct StaticGuard {
    std::string guard, ctor, helper, vectorLoop; TypeId ctorSig; bool aborts, built, defaulted, zeroed, copied, list, registered;
    bool array;     // an array of a class built by its loop, vectorLoop, if any; `helper` destroys it at exit
    bool laid;      // laid down as data, no constructor to run: the registration alone
    ListBuilt elements;     // an array of a class built from a braced list, or an initializer_list's backing array: each element
    TypeId listOf;          // the initializer_list the braces were made into, where a constructor took one
    std::string temporary, temporaryHelper;     // a reference's [class.temporary]/5 object, and cl's helper destroying it
    StaticGuard() : aborts(false), built(false), defaulted(false), zeroed(false), copied(false), list(false), registered(false),
                    array(false), laid(false) {}
};

// One object of the init function (M3b.3): its `var` typed, its symbol, how it was built, and a template static's guard.
struct DynamicInit { TypedId var; std::string symbol, once; StaticGuard built; };

// A `new` or `delete` as the parser built it (M3b.2): the global allocation function it called, the type made or freed,
// the initialiser - 0 none, 1 value-initialised, 2 one value - and `why` where the SSA lowering may not take it.
struct NewFacts {
    std::string symbol, why, ctor;   // ctor: the constructor `new T(...)` calls on the storage, its type with `T *` first
    std::string vectorLoop;          // `new T[n]` of a class: the function building each element, given the array and n
    std::string release;             // the class's own deallocation function a `new` gives its storage back by, else none
    TypeId made, ctorSig;
    std::string dtor;       // a `delete`'s: the destructor it runs first, or none where `dslot` names the deleting slot
    TypeId dtorSig;
    int dslot;
    bool array, placed;     // placed: the reserved placement form, `new (p) T` - no allocation, the address given
    bool ctorZero, ctorDefaulted;    // the object zeroed before the constructor; defaults filled the written arguments out
    bool bytesCopied;       // `new T(t)` of a class with constructors and a trivial copy: t's bytes stored, no constructor
    int init;               // 0 none, 1 `()` or `{}`, 2 one value, 3 a braced list of values
    bool nothrow;           // `new (std::nothrow) T`: the tag the first part, the result null-checked before anything is built
    int cookie;             // an array's cookie: the bytes in front of it holding its count; a `delete[]`'s, read back
    TypeId allocSig;        // a placement `new` of the program's allocation function `symbol`: its type, the size first
    int userArgs;           // and how many placement arguments, the new-expression's first parts
    ListBuilt list;         // `new T{...}` of an aggregate: its members built as the parser recorded
    NewFacts() : dslot(-1), array(false), placed(false), ctorZero(false), ctorDefaulted(false), bytesCopied(false), init(0),
                 nothrow(false), cookie(0), userArgs(0) {}
};

// What a sizeof, alignof or noexcept folded to, or an integer or character literal's value, with its type.
struct Folded {
    long long value;
    TypeId type;
    bool has;
    Folded() : value(0), has(false) {}
};

// [basic.lval]: an expression's value category as the Typer can say it; Unknown where it cannot - never a guess.
enum class ValueCategory : std::uint8_t { Unknown, Lvalue, Xvalue, Prvalue };

struct TypedNode {
    syntax::NodeId syntax;
    const Type *type;           // null where the subset does not reach
    std::uint32_t first, count;
    syntax::NodeId decl;        // a name's: the `var` node it names, none for one at file scope
    // **The parser's facts for this node, copied as it was typed** (M3b.0): its record (an index into
    // TypedTree::resolution, 0 none), a cast's named type, what it folded to, and a literal's token (0 none).
    std::uint32_t resolved;
    TypeId castType;            // a cast's type as named; a static_cast or const_cast to a reference keeps its `&`
    ValueCategory category;     // set where `type` is (Typer::category); a cast's by its record: `static_cast<T &&>` an xvalue
    Folded folded;
    std::uint32_t literal;
    std::uint8_t initForm;      // a `var`'s initialiser form: 0 none, 1 `= e` or `(e)`, 2 a braced list, 3 empty braces
    std::uint8_t forParts;      // a `for`'s parts present: 1 init, 2 condition, 4 step, 8 recorded at all
    std::uint8_t bounds;        // an array `var`'s written bounds, its first parts; its values follow them
};

class TypedTree {
public:
    TypedTree() { nodes_.push_back(TypedNode()); resolutions_.push_back(Resolution()); literals_.push_back(Token()); labels_.push_back(std::string()); }
    TypedId add(syntax::NodeId syn, const Type *type, const std::vector<TypedId> &children,
                syntax::NodeId decl = syntax::NodeId());
    const TypedNode &node(TypedId id) const { return nodes_[id.v]; }
    TypedId child(TypedId id, std::uint32_t i) const { return children_[nodes_[id.v].first + i]; }
    std::size_t size() const { return nodes_.size() - 1; }
    // The record and the other facts of node `id`, each set once as the Typer types it (M3b.0).
    void setResolution(TypedId id, const Resolution &r);
    void setCast(TypedId id, TypeId to, ValueCategory is);
    void setCategory(TypedId id, ValueCategory is) { nodes_[id.v].category = is; }
    void setFolded(TypedId id, long long value, TypeId type);
    void setInitForm(TypedId id, int form) { nodes_[id.v].initForm = static_cast<std::uint8_t>(form); }
    void setForParts(TypedId id, int parts) { nodes_[id.v].forParts = static_cast<std::uint8_t>(parts | 8); }
    void setBounds(TypedId id, int n) { nodes_[id.v].bounds = static_cast<std::uint8_t>(n); }
    // A string literal's token comes with the label the program's data holds its bytes under (M3b.1: the lowering's `addr`).
    void setLiteral(TypedId id, const Token &token, const std::string &label = std::string());
    const Resolution &resolution(TypedId id) const { return resolutions_[nodes_[id.v].resolved]; }
    // The token a literal node was read from; `node(id).literal` says whether there is one, and 0 gives an End token.
    const Token &literal(TypedId id) const { return literals_[nodes_[id.v].literal]; }
    const std::string &stringLabel(TypedId id) const { return labels_[nodes_[id.v].literal]; }
private:
    std::vector<TypedNode> nodes_;
    std::vector<TypedId> children_;
    std::vector<Resolution> resolutions_;    // index 0 is the none record
    std::vector<Token> literals_;            // index 0 is no token
    std::vector<std::string> labels_;        // beside literals_: a string literal's label, else empty
};

// **The census of what the typed tree covers** (M2.15): every function the backends emit, split into those whose body the
// grammar read - each with a syntax root, found by symbol - and those the compiler wrote, counted by kind.
struct Census {
    std::vector<std::pair<syntax::NodeId, std::size_t> > bodies;    // a root and the index of the function it defined
    std::vector<std::pair<std::string, int> > synthesised;          // kind, count
    int emitted = 0;
};


class Typer {
public:
    explicit Typer(Parser &p) : p_(p) {}
    // One function's syntax, typed; its parameters and locals are its scopes.
    TypedId typeFunction(syntax::NodeId fn);
    // One full-expression typed on demand during the parse (M6d S6): no scopes, so a name is the record the parser made.
    TypedId typeExpression(syntax::NodeId e) { scopes_.clear(); return node(e); }
    // M8.2: an argument of a read body typed under Templates::bound_'s `binding` before the body is (Templates::callArgTypes).
    TypeId typeUnder(syntax::NodeId e, const std::string &binding);
    TypedId typedUnder(syntax::NodeId e, const std::string &binding);     // the same, its node kept for the constant evaluator
    ValueCategory category(syntax::NodeId id, TypedId made, const std::vector<TypedId> &kids) const;
    // The body of `symbol` - its own, or M8.2's read typed under its binding where Templates made it so.
    TypedId typeBody(syntax::NodeId fn, const std::string &symbol);
    TypeId declaredReturnOf(syntax::NodeId fn, const std::string &symbol) const;
    const TypedTree &tree() const { return tree_; }
    // **-check=typed**: the census, untyped expressions by kind, and each node's record held against the parser's maps.
    static std::string check(Parser &p, const Program &program, const Source &src, int *differ);
    // **-dump=typed** (R12): every body the census finds, typed; a node a line - kind, parts, text, type, record, folded value.
    static std::string dump(Parser &p, const Program &program);
    static Census census(const Parser &p, const Program &program);
    // Facts of a function's declaration the lowering is told (M3b.1): its return type as written, and whether its body is a try.
    TypeId declaredReturn(syntax::NodeId fn) const;
    bool wrappedBody(const std::string &symbol) const;
    bool plainFunctionTry(const std::string &symbol) const;   // wrapped only by an ordinary function's try block
    std::string specFilter(const std::string &symbol) const;  // an ordinary function's throw(...) filter; empty if none
    bool ctorTry(const std::string &symbol) const;            // a constructor's function try block, its handlers after its body
    bool noexceptWrap(const std::string &symbol) const;       // a noexcept body the parser wrapped in a catch-all that aborts
    // A body read in a class's, a namespace's or a template's scope (Parser::scopedFunctions_), which the adapter left alone too.
    int scopedBody(syntax::NodeId fn) const;
    bool isConstructor(syntax::NodeId fn) const;   // a `function` node the parser read as a constructor
    // What Sema emits after the parse - a class's type_info - goes into `program`: parse()'s own local is gone by then.
    void emitInto(Program &program);
    std::string typeInfoSymbol(TypeId t) const;   // the type_info a catch of t names, Sema's; empty where none can be made
    std::string unnamedCaught(syntax::NodeId handler) const;   // what an Itanium `catch (T)` with no name named; empty otherwise
    bool memberZeroed(const std::string &ctor, const std::string &member) const;   // `: m()` zeroes before its constructor
    int dynamicCast(syntax::NodeId cast, std::string &src, std::string &dst) const;   // 1 a runtime walk, 2 an upcast, 3 to void *, 0 none
    bool typeidSymbol(syntax::NodeId id, std::string &symbol) const;   // a typeid's type_info; empty where read at run time
    // A Microsoft `catch (T)` with no name: the descriptor the parser named, whether by reference, HT_IsConst.
    bool microsoftUnnamedCaught(syntax::NodeId handler, std::string &descriptor, bool &byRef, bool &isConst) const;
    // The Microsoft ThrowInfo a throw of t names (`_TI1H`), where the parser finished the chain for a throw; empty otherwise.
    std::string microsoftThrowInfo(TypeId t) const;
    // The Microsoft type descriptor a catch of t names (`??_R0H@8`) and HT_IsConst, where the parser finished a chain for the type.
    bool microsoftCatchDescriptor(TypeId t, std::string &descriptor, bool &isConst) const;
    bool constructed(TypeId cls) const;          // a class some constructor builds, written or implicit
    bool assigned(TypeId cls) const;             // a class with an operator= of its own, written or implicit
    bool newFacts(syntax::NodeId id, TypedId typed, NewFacts &out) const;  // a `new` or `delete` node's facts (a made body's by `typed`)
    // A range-based for over a class object with pointer iterators: the records of its begin and end calls; false otherwise.
    bool rangeCalls(syntax::NodeId id, Resolution &begin, Resolution &end, std::vector<Resolution> &iter) const;
    bool caughtCopy(syntax::NodeId handler, std::string &symbol, TypeId &signature) const;   // a by-value catch's copy constructor
    bool defaultInit(TypeId cls, const std::string &member) const;   // the member has an initialiser of its own
    // The member initialisers the parser replayed into written constructor `ctor`, and the defaults its hand-built calls were
    // completed by, typed; then each by "class::member" or "^name".
    void typeMemberDefaults(const std::string &ctor);
    void typeAggregateDefaults();   // what a braced list leaves to member initialisers ([dcl.init.aggr]/7, C++14)
    TypedId memberDefault(const std::string &ctor, const std::string &member) const;
    bool staticGuard(const std::string &symbol, StaticGuard &out) const;   // false where guardOnce built none
    bool dynamicInits(std::vector<DynamicInit> &out, bool tls);    // the init function's or __tls_init's, in order; false where one was not recorded whole
    bool guardedStatic(const std::string &symbol) const;  // a static local built at run time, under its guard   // a pack was expanded in the body: one node stands for its members   // Parser::scopedFunctions_'s bits, 0 for a body at file scope
    // The constructor the parser chose, in constructor `ctor`, for a member an entry at `pos` names (0: one the list leaves alone), and
    // whether default arguments were added to the written ones; false where it built none. A class's destructor's symbol.
    bool sameString(const std::string &a, const std::string &b) const;     // typedApart's: a made string and its replay's
    bool memberBuilt(const std::string &ctor, const std::string &member, std::uint32_t pos, std::string &symbol, TypeId &signature,
                     bool &defaulted) const;
    std::string destructorSymbol(TypeId cls) const;
    // The vptr stores the parser made in a written constructor or destructor `fn`; false where it made none.
    bool vptrStores(const std::string &fn, std::vector<VptrStore> &out) const;
    // Itanium's C2 or D2 `symbol` handed a VTT: the C1 or D1 symbol its records are keyed by; empty for any other function.
    std::string vttSplit(const std::string &symbol) const;
    int baseVtt(const std::string &fn, const std::string &baseTag) const;   // the sub-VTT entry `fn` hands a base; -1, none
    long long vbaseOffsetSlot(TypeId cls, TypeId vbase) const;   // Itanium's vbase_offset slot of vbase in cls; 0, none
    bool msVbaseCtor(const std::string &symbol) const;   // a Microsoft constructor handed cl's most-derived flag, last
    // What `fn`'s most-derived guard stores and builds in order - or the virtual bases Itanium's C1 builds or D1 destroys, storing none.
    bool msVbaseInit(const std::string &fn, std::vector<VptrStore> &vbptrs, std::vector<std::string> &order) const;
    // A local's constructor, its signature with `this`, defaults added, zeroed first ([dcl.init]/8); false where none built it.
    bool localBuilt(syntax::NodeId var, std::string &symbol, TypeId &signature, bool &defaulted, bool &zeroed) const;
    // The initializer_list parameter a local's braces of `count` flat elements - its `var` node's parts - were made into.
    bool localList(syntax::NodeId var, TypeId &param, std::uint32_t &count) const;
    // A braced list's elements, each with its construction: an array local's by its `var`, a local's initializer_list's
    // by its `var`, a braced argument's by its `{}` node; false where the parser recorded none (a list of scalars).
    bool listBuilt(syntax::NodeId node, ListBuilt &out) const;
    template <class Record> void copyListBuilt(const Record &r, ListBuilt &out) const;
    template <class Record> void copyStaticGuard(const Record &r, StaticGuard &out) const;
    bool memberList(const std::string &ctor, const std::string &member, std::uint32_t pos, TypeId &param, std::uint32_t &count) const;
    // The constructor a class temporary `T(...)` at node `id` was built by, and whether `T()` zeroed the object first.
    bool temporaryBuilt(syntax::NodeId id, std::string &symbol, TypeId &signature, bool &zeroFirst) const;
    // The converting constructor that made a temporary of the value at node `id` (Parser::userConversion); false where none.
    bool convertedBuilt(syntax::NodeId id, std::string &symbol, TypeId &signature) const;
    bool convertedTo(syntax::NodeId arm, const Type &c) const;
    // The copy a by-value argument at node `id` (of class `cls`, if given) was made by (Parser::materialiseCopy), or `elided`.
    bool argumentCopy(syntax::NodeId id, TypeId cls, std::string &symbol, TypeId &signature, bool &elided) const;
    // What a `return` of a class with a copy of its own built (Parser::ReturnBuilt): false where the parser recorded none.
    bool returnBuilt(syntax::NodeId ret, int &form, std::string &symbol, TypeId &signature) const;
    bool namedReturnLocal(syntax::NodeId var) const;   // the local nrvoCandidate chose: built in the caller's object
    bool elidedInto(syntax::NodeId var, syntax::NodeId call) const;   // the call's result built straight into the local
    // The operator-> calls `->` on the class value at node `operand` made, in order ([over.ref]); false where it made none.
    bool arrowCalls(syntax::NodeId operand, std::vector<Resolution> &out) const;
    bool conversionCall(syntax::NodeId operand, Resolution &out) const;   // the conversion function the class value at `operand` was converted by
    bool assignCall(syntax::NodeId value, TypedId typed, std::string &symbol, TypeId &signature) const;   // `a = value`'s operator=
    bool closureFacts(syntax::NodeId id, ClosureFacts &out) const;   // a lambda's, where the parser kept them and every source was found
    // --health (M8.8, defined in HealthChecks.cpp): the function table, read only, and the type a handle names, spelled.
    const SignatureTable &functionTable() const;
    std::string spelled(TypeId t) const;
    void healthClasses(const Source &src, std::vector<struct HealthFinding> &out) const;   // W125, W128, I127
    void healthDiagram(const Source &src, std::vector<struct HealthClass> &out) const;     // the diagram's classes
    // Whether the function of this symbol is a template specialization (Signature::fromTemplate): its body is a replay.
    bool fromTemplate(const std::string &symbol) const;
    // The census's counts as the report spells them, "functions=N bodies=K synthesised=M", and the kinds behind M.
    static std::string censusLine(const Census &c);
    static std::string censusKinds(const Census &c);
private:
    TypedId node(syntax::NodeId id);
    // The parser's record, cast type, folded value and literal token for syntax node `id`, copied onto typed node `t`.
    void record(syntax::NodeId id, TypedId t);
    // A Parser::Resolved onto the typed tree's record, field for field, its two types as the table's handles - defined in
    // the class, which cxx3 needs of a member template, and a member because Parser::Resolved is the Typer's to see.
    template <class R> static Resolution copied(const R &r) {
        Resolution out;
        out.what = r.what;
        out.type = TypeTable::id(r.type);
        out.owner = TypeTable::id(r.owner);
        out.symbol = r.symbol;
        out.serial = r.serial;
        out.value = r.value;
        out.isConst = r.isConst;
        out.isThreadLocal = r.isThreadLocal;
        out.isVolatile = r.isVolatile;
        out.viaWrapper = r.viaWrapper;
        out.hasThis = r.hasThis;
        out.indirect = r.indirect;
        out.vslot = r.vslot;
        out.name = r.name;
        return out;
    }
    // -check=typed's half for the copy: what on typed node `t` is not the parser's (under `binding`'s types), or nothing.
    static std::string recordDiffers(const Parser &p, const TypedTree &tree, TypedId t, const std::string &binding);
    // boundClassNew's `new`: the read's Node<$T0> (or its pointer) is the class need made under `binding` - record's and recordDiffers'.
    static TypeId classNewType(const Parser &p, const std::string &binding, std::uint32_t id, TypeId t);
    // `T v` (Templates::valueShape's `types`): the value's declared type under `binding`, where the read held int - record's and recordDiffers'.
    static TypeId madeValueType(const Parser &p, const std::string &binding, std::uint32_t id, TypeId t);
    // A `sizeof`'s type and a `sizeof...`'s count as `binding` holds them, for recordDiffers alone: record never asks these.
    static TypeId boundMeasured(const Parser &p, const std::string &binding, TypeId t);
    static TypeId boundHeld(const Parser &p, const std::string &binding, const Type &t);     // any type under the binding, an id by its key
    static TypeId boundLocalMember(const Parser &p, const std::string &binding, const Type &t);
    static bool boundArgument(const Parser &p, const std::string &binding, TemplateArg &a);
    static bool boundWorth(const Parser &p, const std::string &binding, const DepExpr &e, long long &out);
    static long long boundExtents(const Parser &p, const std::string &binding, const TypedTree &tree, TypedId t, const Type &z, std::uint32_t c);
    static long long boundCount(const Parser &p, const std::string &binding, const std::string &text);
    const Type *expression(syntax::NodeId id, const std::vector<const Type *> &parts);
    const Type *literal(syntax::NodeId id);
    const Type *named(syntax::NodeId id, syntax::NodeId *decl);
    // Slice 2b: while a read body is typed, each template parameter's type is its argument's; else nothing is bound.
    std::string binding_;                                   // the symbol whose Templates::Bound is in force, empty for none
    std::string lowered_;     // the binding of the read typeBody last returned, which the lowering asks after binding_ is cleared
    TypeId bound(TypeId t) const;
    void scopedCheck(syntax::NodeId id, TypeId from) const;
    bool pointerTaken(TypeId from, TypeId to) const;     // cx-m87u
    static const Type *autoType(const Parser &p, const std::string &binding, syntax::NodeId id);     // m8r5k47: an `auto` local's type
    TypeId boundValue(TypeId t) const;      // an expression's type under the binding (Templates::valueUnder)
    // Where two typed bodies differ for the lowering, empty if nowhere; a local's serial, a frame fact, is the replay's (`serials`).
    std::string typedApart(TypedId a, TypedId b, std::map<int, int> &serials, std::vector<std::pair<TypedId, TypedId> > &locals) const;
    const Type *resolvedType(syntax::NodeId id, syntax::Kind kind) const;
    // A call's record under the binding (Templates::dependentCall) or the parser's (Parser::call); else `what` None.
    Resolution boundCall(syntax::NodeId id) const;
    static Resolution addressOf(const Parser &p, std::size_t f);
    // A made body's `o.fp(x)` (Templates::pointerCallee): no record - record's and recordDiffers'.
    static bool pointerCall(const Parser &p, const std::string &binding, syntax::NodeId id);
    static Resolution pointerCallRecord(const Parser &p, const std::string &binding, syntax::NodeId id);
    static Resolution appliedRecord(const Parser &p, const std::string &binding, syntax::NodeId id);     // `o.*p`'s and its call's
    static bool elidedLocal(const Parser &p, const std::string &binding, syntax::NodeId id);
    // The kind of boundCall's record for node `id`, chosen function `c` - one answer, which recordDiffers holds it to.
    static Resolution::What boundWhat(const Parser &p, syntax::NodeId id, std::size_t c);
    TypeId boundMember(syntax::NodeId id, TypeId object);     // `o.m` or `p->m` of a bound class, recorded as Parser::memberRecord
    std::unordered_map<std::uint32_t, Resolution> boundMembers_;
    std::unordered_map<std::uint32_t, std::pair<std::string, TypeId> > boundAssigns_;     // a made body's, by typed node
    std::unordered_map<std::uint32_t, NewFacts> boundNew_;     // a made body's `new` and `delete`, by typed node (R5-i)
    const Type *recordedValue(syntax::NodeId id);
    void closureSources(syntax::NodeId id);
    int recorded_ = 0;      // nodes typed from a Value record, the parser's own answer: not independent agreement
    // Where a node's type came from, if not the typer's own rule: 'e' an entity's record, 'v' a Value record (C3).
    std::unordered_map<std::uint32_t, char> source_;
    struct Declared { const Type *type; syntax::NodeId decl; };
    Parser &p_;
    TypedTree tree_;
    std::vector<std::unordered_map<std::string, Declared> > scopes_;
    std::map<std::string, TypedId> memberDefaults_;    // typeMemberDefaults' nodes, by "constructor|class::member"
    std::unordered_map<std::uint32_t, TypedId> aggregateDefaults_;     // typeAggregateDefaults' nodes, by syntax node
    std::unordered_map<std::uint32_t, std::vector<syntax::NodeId> > closureSources_;   // a lambda's capture sources, by node
    // A nested `{}` of an aggregate's initialiser, by node: the subobject it initialises, where no brace was elided before it.
    std::unordered_map<std::uint32_t, TypeId> braced_;
    void expectBraces(syntax::NodeId list, TypeId t, std::uint32_t first = 0);
    void expectArguments(syntax::NodeId call);
};

}   // namespace sema
