#pragma once

// **The symbol tables' entries, out of the parser.** M2 step 1 (doc-cxx3/M2-PLAN.md): Sema's interfaces
// return these, and a type nested in Parser cannot be named before Parser is complete. The parser keeps
// a typedef for each, so its code names them as it always did.

#include "../Ast.h"
#include "../Lexer.h"
#include "../Type.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace sema {

struct Local {
    std::string name;
    int offset;
    const Type *type;
    bool isConst;
    std::string staticName;
    bool isRegister = false;
    // [expr.const]: a const object of integral type initialised with a constant
    // expression *is* one, so its value has to be kept where fold() can find it.
    // The object still has an address; this is what it is worth when read.
    bool isConstantValue = false;
    long long constantValue = 0;
    // **And the same for a floating one.**
    bool isConstantDouble = false;
    long double constantDouble = 0;
    // A const local read in a lambda for its value only: no odr-use, no capture ([expr.prim.lambda]/12, 1.27).
    bool constantOnly = false;
    // A template's read: initialised from a value-dependent name, its constant the read's stand-in alone (M8rev L2).
    bool valueDependent = false;
    bool waits = false;     // and from anything value-dependent, marked or not (Parser::valueWaits)
    std::uint32_t init = 0;     // cx-m87cl: a read's const local's initialiser, where a binding may change its value: a lambda in it folds it
    // **[class.copy]/31 elides a `return` copy, and excludes a parameter.**
    bool isParameter = false;
    // A by-value class parameter that arrived by address is lowered to a reference, so by its slot alone it looks like `T &t`.
    bool byValueByAddress = false;
    // **[stmt.dcl]/3: a jump may not enter this object's scope** - set for an automatic object with an initialiser, a constructor or a destructor, the three things a jump landing past its declaration would skip.
    bool guardsJump = false;
    // A member of a local anonymous union: its slot is the union's, given back once, by the union.
    bool sharesSlot = false;
    // Which object this is: two locals of one function may share a frame slot once the first's scope has closed.
    int serial = 0;
    // The scope that declares it (Parser::scopeIds_, later is inner): an enumerator of an inner block hides it.
    std::size_t scope = 0;
    // Its position among a trailing return type's parameters, unnamed ones counted - `fp_`, `fp0_`.
    int trailingParam = -1;
    // Whose length an array's initialiser gave: 1 an array written `[]`, 2 one a read's bound over a parameter left open.
    int sizedByInit = 0;
    // cx-m87u: a read's const int local's initialiser as its expression, for a bound that names it; and the fewest elements the
    // braces of an array with a bound over an expression need, a level at a time.
    const DepExpr *worth = nullptr;
    std::vector<long long> leastBounds;
    int staticRead = -1;     // a read's static local laid down as data: its object, by index (Templates::keepStatic)
    // A static or extern thread_local in a block, and whether a use goes through its wrapper.
    bool isThreadLocal = false;
    bool tlsViaWrapper = false;
    bool isVolatile = false;     // written `volatile`: every access a volatile load or store (M3b.4 round 6)

    // C++11 has no aggregate with a member initialiser, so the braces call this.
    Local(std::string name = std::string(), int offset = 0, const Type *type = nullptr,
          bool isConst = false, std::string staticName = std::string())
        : name(std::move(name)), offset(offset), type(type), isConst(isConst),
          staticName(std::move(staticName)) {}
};

struct GlobalSym {
    std::string name;
    std::string symbol;
    const Type *type;
    bool isConst;
    bool emitted;
    bool hasInit;
    bool isConstantValue;   // as for Local, above
    long long constantValue;
    bool isConstantDouble = false;  // and the floating one, as for Local
    long double constantDouble = 0;
    // **thread_local** - [basic.stc.thread]: whether a use reaches it through the ABI's wrapper
    // or guard (declared elsewhere, or built by __tls_init), and whether it has external linkage.
    bool isThreadLocal = false;
    bool tlsViaWrapper = false;
    bool tlsExternal = false;
    bool isVolatile = false;     // as for Local, above

    // C++11 has no aggregate with a member initialiser, so the braces call this.
    GlobalSym(std::string name = std::string(), std::string symbol = std::string(),
              const Type *type = nullptr, bool isConst = false, bool emitted = false,
              bool hasInit = false, bool isConstantValue = false, long long constantValue = 0)
        : name(std::move(name)), symbol(std::move(symbol)), type(type), isConst(isConst),
          emitted(emitted), hasInit(hasInit), isConstantValue(isConstantValue),
          constantValue(constantValue) {}
};

// **`throw(T...)` as written**, adjusted by [except.spec]/2; `throw()` is noexcept and not one of these.
struct DynamicSpec {
    bool written = false;
    std::vector<const Type *> types;
    std::size_t pos = 0;
    bool sameSet(const DynamicSpec &o) const;
};

// A namespace a using-directive opened, the prefix its names count as declared under, and the one the directive stands in ([namespace.udir]/2).
struct OpenedNamespace { std::string name, level, from; };

struct Signature {
    std::string name;
    std::string symbol;
    const Type *returns;
    std::vector<const Type *> params;
    bool variadic;
    bool defined;
    std::size_t pos;
    // A name with C linkage, and `main`, carry one symbol and so can hold one function.
    bool cLinkage;
    // The class this belongs to, empty for a free function. A member is
    // keyed in the table as "Point::get", so overload resolution works on
    // members with no second implementation of it.
    std::string owner;
    bool constThis;
    Access access;
    bool isVirtual;
    // **`explicit` on a constructor**, which changes nothing about the function and only about who may pick it.
    bool isExplicit = false;
    // **A static member function is a member in every way but the one that matters at a call**.
    bool isStaticMember = false;
    // **`noexcept` on this function**, which in C++11 is not part of its type.
    bool isNoexcept = false;
    DynamicSpec spec = DynamicSpec();
    // **Nobody wrote this one.** An implicitly declared special member is put in the
    // table so overload resolution finds it, and given a body only if something
    // calls it - which is what keeps the symbol list level with the oracles.
    bool implicit = false;
    bool used = false;
    // A ranked-only member template's body error, reported if it is chosen ([temp.inst]/3).
    std::string bodyFailure;
    // What this candidate's body used, marked only once it is chosen (M1, std::function's converting candidates).
    std::vector<std::size_t> deferredUses;
    std::size_t bodyFailurePos = 0;
    // **A specialization is a candidate like any other, and loses a tie.**
    // [over.match.best]: where a specialization and an ordinary function are equally
    // good, the ordinary one wins. Its unbound parameter list serves [temp.func.order].
    bool fromTemplate = false;
    const Type *pattern = nullptr;
    // Defined inside its class, so [dcl.inline]/6 makes it inline and never the key function.
    bool inlineBody = false;
    // `= delete` - [dcl.fct.def.delete]: ranked like any other candidate, and refused where chosen.
    bool deleted = false;
    // **The ref-qualifier, half of a member's identity beside its const** - [over.load]/2.
    RefQual refThis = RefQual::None;
    // A member's parameters as written, where that differs (Linkage::manglingType): Microsoft spells these, M8.3 respells them.
    std::vector<const Type *> written;

    // C++11 has no aggregate with a member initialiser, so the braces call this.
    Signature(std::string name = std::string(), std::string symbol = std::string(),
              const Type *returns = nullptr,
              std::vector<const Type *> params = std::vector<const Type *>(),
              bool variadic = false, bool defined = false, std::size_t pos = 0,
              bool cLinkage = false, std::string owner = std::string(),
              bool constThis = false, Access access = Access::Public, bool isVirtual = false)
        : name(std::move(name)), symbol(std::move(symbol)), returns(returns),
          params(std::move(params)), variadic(variadic), defined(defined), pos(pos),
          cLinkage(cLinkage), owner(std::move(owner)), constThis(constThis), access(access),
          isVirtual(isVirtual) {}
};

// One step of a frame's layout as the parser takes it (Parser::logFrame), for M8.2 2c's check of a frame laid from a read.
// node: the expression an 'a' slot holds (a dependent value kept, or a class argument when `argument`), layFrame's binding.
// var: a 'd' local's own `var` node, where the read noted one (noteDeclaredLocal).
struct FrameEvent { char kind; const Type *type; int align, offset, serial; std::string name; bool param; int block; const Type *from;
                    std::uint32_t node; bool argument; std::uint32_t var; };

// R3 3R-b: a static data member's declarator as the read took it (the token after its name and bounds), and a typedef's
// `typedef` with its two shapes: one declarator ending in `last`, and `typedef head<angled...> angledName;`. 3R-l step 8: `initTo`,
// where its `= v` or `{...}` after `after` ends at depth 0, as logOutline scanned it (`after` itself if neither is written).
struct StaticPlace { std::string name; std::size_t after, namePos; bool cx; std::uint32_t init; std::size_t end, initTo; };     // 3R-d: `= init`'s node and end, 0 if none
struct BoundPlace { std::string name; std::size_t open, close; std::uint32_t node; };     // 3R-i: a data member's only bound over values
struct TypedefPlace { std::size_t at; bool one; std::string last, head, angledName; std::vector<std::string> angled; };
struct OutlineMark { std::size_t pos; char what; bool angle; std::string text; bool boxed; };     // 3R-l: namedLater's token - '{' 'b' '}' ';' 's' (static, typedef) 'i' (an identifier); boxed: alone in `[ ]`

// R3 3R-a: one member declaration of a read class body (Parser::memberLog_); kind by branch, the first class key and `enum` its
// decl-specifiers read (npos if none), and what it added to each table (its sizes before, until the next declaration).
struct MemberRecord {
    enum Kind { Declaration, Template, Using, Friend } kind;
    std::size_t start, classKeyAt, enumAt;
    bool enumPlain, enumNamed, enumsOther;     // `enum [E] { ... };` alone, as a class body's enumeration; a second `enum` read
    std::size_t members, statics, enumerators, functions, typedefs;
    std::vector<StaticPlace> placed;     // 3R-b: each static data member it declared
    std::vector<TypedefPlace> typedefsAt;
    std::vector<std::pair<std::size_t, std::size_t> > nested;     // 3R-c: a nested class read by path, its key and `}`
    std::size_t enumEnd;     // 3R-e: the `enum` at enumAt: its `}`, its name, each enumerator with its `= value`'s node (0 if none)
    std::string enumTag;
    std::vector<std::pair<std::string, std::uint32_t> > listed;
    std::vector<std::pair<std::string, std::size_t> > nestedNames;     // 3R-g: each one's name, and its key's position
    std::vector<BoundPlace> bounds;     // 3R-i: each data member's bound, and a `static_assert`'s `,` and condition's node (0 if none)
    std::size_t assertComma;
    std::uint32_t assertCond;
    bool usingWritten;     // 3R-k: it begins `using` (a using-declaration, an alias, a member alias template)
    std::size_t bodyFrom, bodyTo;     // 3R-k: a member function's held body, its mem-initialisers' `:` (or `{`, `try`) to past its `}`; 0 if none
    std::vector<std::pair<std::string, std::size_t> > dataNames;     // 3R-l: each non-static data member's name and its position
    bool assertWritten;     // 3R-l: it is a `static_assert`
    std::vector<OutlineMark> outline;     // 3R-l step 7: its tokens namedLater asks, in order (logOutline, at the body's `}`)
    ::Kind enumKind;     // the integer the read chose for its `enum`, over the parameters' stand-ins ([dcl.enum]/6)
};

// R3 3R-j: a read class's `#pragma pack` and `alignas`; 3R-l step 9: its tokens' outline before its first member (all, if none).
struct ReadHead { int pack = 0; bool alignasRead = false; std::vector<OutlineMark> outline; };

struct TypedefName {
    std::string name;
    const Type *type;
};

// A block's function declaration still in scope, by its symbol and scope depth: it hides the name's others, templates too.
struct BlockFunction { std::string name, symbol; std::size_t depth; };

// A deduced call's specializations, by symbol, of the templates it reaches: an earlier call's is no candidate ([temp.over]/1).
struct DeducedSet { std::vector<const Type *> patterns; std::vector<std::string> made; };

struct EnumConst {
    std::string name;
    long long value;
    // The enumeration's type when an enum-base chose one, else null: int.
    const Type *type;
    // A bound non-type template parameter's declared type, which only a signature's expression spells.
    const Type *paramType = nullptr;
    // A template's read: a non-type parameter standing for itself, or an enumerator made from one (M8rev L2).
    bool valueDependent = false;
    // A local enumeration's enumerator: its function's symbol and block, `f#3`, the block that declares it ([basic.scope.block]).
    std::string owner;
    std::size_t scope = 0;     // and that block's Parser::scopeIds_ entry, to order it against a Local's
    std::uint32_t init = 0;    // cx-m87s: and in a read, the node of the last `= e` at or before it, 0 for none
    long long past = 0;        // how many enumerators after that one
    bool typeWaits = false;    // a read's, of an unnamed enumeration with a value over the parameters: its integer is the binding's

    // C++11 has no aggregate with a member initialiser, so the braces call this.
    EnumConst(std::string name = std::string(), long long value = 0,
              const Type *type = nullptr)
        : name(std::move(name)), value(value), type(type) {}
};

// A read's local enumerator, EnumConst's `init` and `past`, and the enum-base its value under a binding has to fit, or null (cx-m87am).
struct EnumFit { std::uint32_t init; long long past; const Type *base; };

// A vptr a constructor or destructor stores (M3b.2): `symbol` + `addend` into the word `at` bytes from `this`,
// the symbol empty where the value comes from a VTT or the word sits below a virtual base.
struct VptrStore {
    int at;
    std::string symbol;
    long long addend;
    // Itanium's C2 or D2: the value VTT entry `vttEntry` where `fromVtt`; a word below a virtual base, where `viaVBase`,
    // at `this` moved by the vbase_offset `vbaseSlot` bytes before the vptr at `this`, then by `fromVBase`.
    bool fromVtt, viaVBase;
    int vttEntry;
    long long vbaseSlot, fromVBase;
};

// The four tables' sizes before a declaration, so the entries it added can be aliased.
struct TableSizes { std::size_t functions, globals, typedefs, enums; };

// How well one argument matches one parameter, in [over.ics.scs]'s order - the values are compared, so do
// not reorder this enum. The three UserDefined values are one rank with its second standard conversion behind
// it, [over.ics.rank]/3.3, told apart only through the same conversion function (1.27).
enum class Rank { Identity, Qualification, Promotion, Conversion,
                  UserDefined, UserDefinedPromotion, UserDefinedConversion,
                  Ellipsis, None };

// Which side of [over.match.oper] won.
enum class OperatorChoice { None, Member, NonMember };

// **A pack's members as bound**: the types, and for a non-type pack the values beside them,
// the types then being the element type once per value. One per template parameter.
struct PackMembers : std::vector<const Type *> {
    std::vector<long long> values;
    PackMembers() {}
    PackMembers(const std::vector<const Type *> &t) : std::vector<const Type *>(t) {}
};
typedef std::vector<PackMembers> Packs;
// One template parameter as written: `class T` / `typename T`, or a non-type one
// such as `int N`. Nothing is bound to either yet.
struct TemplateParam {
    std::string name;
    const Type *type = nullptr;   // null for a type parameter
    // `T v` after `class T`: the index of T, and `type` is T standing for itself. -1 otherwise.
    int typeOf = -1;
    std::size_t pos = 0;
    // Where its name is, or would be: what clang points at for a template template argument of the wrong kind.
    std::size_t namePos = 0;
    // `class...`
    bool isPack = false;
    // **`template <class> class C`** - [temp.param]/1: a parameter standing for a template, with
    // its own list in `inner`, whose names nothing can refer to. `type` is null, as a type parameter's.
    bool isTemplate = false;
    std::vector<TemplateParam> inner;
    // A default argument, kept as a half-open token range [begin, end) the way a default
    // *function* argument is - instantiation replays tokens, so a default is replayed too, with
    // the earlier parameters bound. begin == 0 means there is none.
    std::size_t defBegin = 0;
    std::size_t defEnd = 0;
    // R2, slice 4b (-templates=subst): a type default read once where it is written, the parameters before it standing for
    // themselves; null with `defUnread` the reason where it was not, and the default is replayed at its use.
    const Type *defPattern = nullptr;
    const char *defUnread = nullptr;
    // Slice 4c: a value default read so - `defExpr` over the parameters before it, folded at the use, or a constant `defValue`;
    // a template default's template is `defPattern`, its name type.
    const DepExpr *defExpr = nullptr;
    long long defValue = 0;
    bool defValued = false;
};

// What is known about a name that names a template. `start` is the
// `template` keyword: instantiation here will be a replay of these
// tokens, so where they begin is the thing worth keeping.
struct TemplateDecl {
    std::string name;
    // The namespace it was declared in, `std::` included. Carried to the
    // specialization for the manglers alone - see Type::templateNamespace.
    std::string ns;
    std::vector<TemplateParam> params;
    bool isClass = false;
    // Written `class` rather than `struct`: a specialization made while the
    // template is only declared has to describe itself the way it was declared.
    bool classKey = false;
    bool defined = false;
    // `template <class T> using Ptr = T *;` - kept with the class templates, its type-id at aliasAt.
    bool isAlias = false;
    std::size_t aliasAt = 0;
    std::string aliasOf;     // `using A = B<T, U>;` over its own parameters in order: B as written (Templates::aliasedClass)
    // **A pattern's stand-in for template template parameter `ttParam`**, entered under the
    // parameter's name while a pattern is read; -1 for every template a program declares.
    int ttParam = -1;
    std::size_t start = 0;
    // The token after the `>` that closed the parameter list, which is
    // where the declaration proper begins. Instantiating is re-reading
    // from here with the arguments bound.
    std::size_t afterParams = 0;
    std::size_t pos = 0;
    // A function template's signature as syntax, read once at the declaration: a `function` over its parameters' `var`s (M8.1).
    syntax::NodeId signature;
    // That read's function type, the parameters standing for themselves: the pattern Itanium spells, read once (M8.2).
    const Type *pattern = nullptr;
    // That read's default arguments (token indices, none if it wrote none) and bare `noexcept`: 4e's substituted declaration.
    std::vector<std::size_t> patternDefaults;
    bool patternNoexcept = false;
    // cx-m87bd: which of `pattern`'s parameters that read wrote const at the top, which its function type drops; none, empty.
    std::vector<bool> patternTopConst;
    // **A member of this class template defined outside it** - `template <class T>
    // T Box<T>::get(int)`. Kept on the class rather than as a template of its own,
    // because that is what it is. Replayed when the class is instantiated.
    struct OutOfLine {
        std::size_t start = 0;
        std::string member;    // "get", or the class's name for a ctor
        bool destructor = false;
        // A constructor, replayed like a held inline one from `start`, the `Box` after `Box<T>::`.
        bool constructor = false;
        // **A static data member, not a member function.**
        bool isData = false;
        // cx-m86q: its `= v`, or `= { v, ... }` where `braced`, read once at the pattern (dataInitRead, -templates=subst), else none.
        std::vector<const DepExpr *> init;
        bool braced = false;
        std::vector<Token> text;   // cx-m87ag: one narrow string literal, its pieces, where that is the initialiser
        // cx-m87ck: a list of lists or of strings, in order: '{' and '}' of an inner list, 'v' the next of `init`, 's' the next of `texts`;
        // 'e' alone, `= {}`. Empty where `init` is the whole of it.
        std::string shape;
        std::vector<std::vector<Token> > texts;
        // cx-m87p: what each plain name in it means outside the class, where no member hides it: a type, or an enumerator's type and value.
        struct Outside { bool isType; const Type *type; long long value; };
        std::map<std::string, Outside> outside;
        bool hasInit = false;      // cx-w103fix: written with an initialiser, read or not
        // A data definition's written type over its own parameters (`outer`), null beside a storage class or constexpr; and
        // `ownArguments`: its qualifier the template-id of those parameters in order.
        const Type *type = nullptr;
        bool ownArguments = false;
        // cx-m87w: a class member's initialiser as written (dataBuildRead): `(1, 2)`, `= 1`, `= X()`, `= X(1)` or none, its
        // arguments numbers, `named` its X - the parameter `param`, if one. `pos`, `at`, `open`: the declarator's place, X's and its `(`'s.
        struct Build {
            bool read = false, written = false, copied = false;
            std::string named;
            int param = -1;
            std::size_t pos = 0, at = 0, open = 0;
            std::vector<Token> args;
        } build;
        std::string boundNamed;    // cx-m87w: the plain name an array member's one bound is written as, `arr[Count]`
        std::vector<Token> bounds; // cx-m87ck: two bounds or more, each one number or name, `grid[Rows][3]`; else none
        // [temp.class.spec.mfunc]: the partial specialization its qualifier names, by its place in `partials`; -1: the primary.
        int partial = -1;
        std::size_t pos = 0;       // its first token's place, for a made definition's diagnostics
        // A member of a nested class, `Tree<T>::It::Deep::count`: "It::Deep", under the specialization.
        std::string nested;
        // `template <class T> template <class U> void S<T>::f(U)`: a member template, its own list and the token after it.
        bool memberTemplate = false;
        std::vector<TemplateParam> outer, own;
        std::size_t ownAfter = 0;
        // Its qualifier the class's parameters in order, one of them under another name than `params`, the class's, give it.
        bool renames(const std::vector<TemplateParam> &params) const {
            bool other = false;
            for (std::size_t i = 0; ownArguments && outer.size() == params.size() && i < params.size(); i++) other = other || outer[i].name != params[i].name;
            return other;
        }
    };
    std::vector<OutOfLine> outOfLine;

    // **A partial specialization: a second body for the argument lists that match a
    // pattern.** Its arguments are patterns rather than types, which is why they are
    // kept as written and matched at every use rather than resolved once.
    struct Partial {
        std::vector<TemplateParam> params;
        bool classKey = false;      // written `class`, as TemplateDecl::classKey says of the primary
        // One written argument. A type argument is a pattern; a non-type
        // one is either a value or one of this specialization's own
        // parameters, which is the only shape of it that deduces.
        struct Arg {
            bool isType = true;
            const Type *type = nullptr;
            bool isParam = false;
            std::size_t param = 0;
            long long value = 0;
            // `R...` written as the last argument of the pattern, where R is this
            // specialization's own pack. It takes every argument the fixed ones in
            // front did not, which lets `L<T, R...>` peel one type off any length.
            bool isPackExpansion = false;
        };
        std::vector<Arg> args;
        std::size_t bodyAt = 0;      // the '{' of its class body
        std::size_t pos = 0;
    };
    std::vector<Partial> partials;

    // ---- A member function template ----
    // `template <int M> CVector<M> head() const { ... }` written inside a
    // class.
    bool isMember = false;
    Access memberAccess = Access::Public;
    std::string ownerTag;
    const Type *ownerType = nullptr;
    std::vector<TemplateParam> classParams;
    std::vector<const Type *> classBinding;
    std::vector<long long> classValues;
    Packs classPacks;           // the class's packs, which the member template's body may expand (L16)
    // **A constructor template**: named by its class's own name, keyed under constructorKey(ownerTag).
    bool isConstructor = false;
    bool isExplicit = false;    // `explicit` on a constructor template, read in the class and replayed past
    // The class's name as the source spells it - `CMatrix` for `CMatrix<3,3>` - which inlineOwnerName_ wants.
    std::string ownerLocal;
    // Declared in its class, defined at namespace scope: replayed from there as written, `C::f` and all.
    bool outOfLineBody = false;
    bool staticMember = false;  // the declaration's `static`, which the definition may not repeat
    std::size_t declaredAt = 0; // the declaration's afterParams, kept when the definition replaces it
    bool layered = false;       // R3 3R-h: read in a class read, its `pattern`'s own parameters after the class's (classParams.size() + i)
    // R5 step 3: what its pattern's read saw past `)` and before the name - the declaration a formed trial declares from.
    bool patternConst = false, patternPlain = false;     // plain: no volatile, exception specification or constexpr
    RefQual patternRef = RefQual::None;
};

// **A pack while a specialization is being read**: the types it was given and, once its function
// parameters have been made, the names they were given - `rest` becomes `rest$0` and `rest$1`, and
// `rest...` in a call is those two names. A non-type pack holds its values beside, of `valueType`.
struct PackBinding {
    std::vector<const Type *> types;
    std::vector<std::string> names;
    bool isValue = false;
    const Type *valueType = nullptr;
    std::vector<long long> values;
    bool standsForItself() const {
        return types.size() == 1 && types[0]->kind() == Kind::TemplateParam && !TypeTable::isPackMember(types[0]);
    }
};
// What a binding does to the two name tables, and how to put them back.
struct Shadow {
    std::string name;
    bool isType = true;
    bool isPack = false;
    bool had = false;
    std::size_t was = 0;
    PackBinding hadPack;
    // A non-type parameter bound as a pattern reference rather than a value
    // - `N` in `V<N>` while a signature is read for deduction.
    bool isParamRef = false;
    bool hadParamRef = false;
    int paramRefWas = 0;
    // A template template parameter is an entry in `templates_` under its name; this is what it hid.
    bool isTemplate = false;
    bool hadTemplate = false;
    TemplateDecl hadDecl;
};

// One vtable slot: the function it currently points at, and enough of the
// declaration to tell an override from an unrelated function of the same name.
// Slots keep the order the base first declared them in, so the views agree.
struct VSlot {
    std::string name;
    std::string symbol;
    std::vector<const Type *> params;
    bool constThis;
    // **A pure virtual holds a slot it has no function for.** The entry is
    // the runtime's own trap, and a class with one of these still in its
    // table is abstract.
    bool pure;
    const Type *returns;     // checked when an override takes the slot
    bool isFinal;            // [class.virtual]/4: no later override may take it
    RefQual refThis;         // `f() &` and `f() &&` take two slots
    bool noThrow = false;    // declared to throw nothing: [except.spec]/5, no override may be looser

    // C++11 has no aggregate with a member initialiser, so the braces call this.
    VSlot(std::string name = std::string(), std::string symbol = std::string(),
          std::vector<const Type *> params = std::vector<const Type *>(),
          bool constThis = false, bool pure = false, const Type *returns = nullptr,
          bool isFinal = false, RefQual refThis = RefQual::None)
        : name(std::move(name)), symbol(std::move(symbol)), params(std::move(params)),
          constThis(constThis), pure(pure), returns(returns), isFinal(isFinal),
          refThis(refThis) {}
};

// **The Itanium vtable group and its address points**: for each base
// subobject with a table in it, by (class, offset in the object), how
// far into the symbol that table's address point sits.
struct VtableGroup {
    std::vector<GlobalPiece> pieces;
    std::map<std::pair<const Type *, int>, int> points;
};

// **The VTT of a class with virtual bases**, by tag: where its own
// constructor finds the sub-VTT for a base, the secondary virtual
// pointer for a subobject, and the virtual VTT for a virtual base.
struct VttLayout {
    std::vector<GlobalPiece> pieces;
    std::map<const Type *, int> subVtt;
    std::map<std::pair<const Type *, int>, int> secondary;
    std::map<const Type *, int> virtualVtt;
};

// One subobject with a vptr, as the constructor's walk finds it.
struct VptrSite {
    const Type *cls;
    int offset;             // in the complete object being laid out
    bool morallyVirtual;    // reached through a virtual base
    const Type *nearestVBase;
    int fromVBase;          // its distance from that virtual base
};
// The final overrider of a base's slot in `root`, and where it sits.
struct Overrider { const Type *cls; int at; std::string symbol; bool pure; };
// One `vcall_offset` in a virtual base's table, and whose function it is for.
struct VcallEntry {
    const Type *cls;
    std::string name;
    std::vector<const Type *> params;
    bool constThis;
    RefQual refThis;
    long long value;
};
// One subobject in a walk, which keeps a visited set: a virtual base is one subobject however reached.
struct Subobject { const Type *cls; int at; };

struct Init {
    bool isList = false;
    ExprPtr value;
    std::vector<Init> items;
    std::size_t pos = 0;
};

// **A `constexpr` function, kept so that fold() can run it.** [dcl.constexpr] in
// C++11 lets the body be one return statement, which makes evaluating a call an
// expression fold. The function is still compiled and callable at run time.
struct ConstexprFn {
    const Expr *value = nullptr;   // owned by the Function in the Program
    std::vector<int> slots;        // parameter frame slots, in order
    std::size_t pos = 0;
    // R5 (m8r5k8), cx-m87x: made from its read, `value` null - the read's return operand, its Bound's symbol, the return
    // type, and each parameter's serial to its slot; the typed fold gives each call's value (Templates::madeCall).
    syntax::NodeId madeNode;
    std::string madeBound;
    const Type *madeType = nullptr;
    std::map<int, int> madeParams;
};

// **A constant object of literal class type** - [basic.types]/10, [expr.const]/2: its scalar
// leaves by byte offset, which is all a constant expression reads of it.
struct ConstLeaf { const Type *type = nullptr; long long i = 0; long double d = 0; };
typedef std::map<int, ConstLeaf> ConstObject;
typedef std::shared_ptr<ConstObject> ConstObjectPtr;
// One step a builder took, as an expression: under a nonzero `guard` (cleared after), for `$i` in
// [0, count) when `loop` >= 0, and only while `$vb` slot `when` is above `above` when `when` >= 0.
struct Effect {
    ExprPtr expr; int guard; int loop; long long count; int when; long long above;
    Effect(ExprPtr e = ExprPtr(), int g = 0) : expr(std::move(e)), guard(g), loop(-1), count(0), when(-1), above(0) {}
};
// A `constexpr` constructor, kept as its steps in order (a null one a statement no constant takes): this slot, then the parameters'.
struct ConstexprCtor { std::vector<const Expr *> steps; std::vector<int> slots; int thisSlot = 0; };

// One frame per call being folded, holding what each parameter slot is worth:
// an integer, or a double when the parameter's type is floating (A11).
// A class parameter holds its object; a pointer to one the object and an offset in it.
struct ConstexprSlot {
    int offset = 0;
    bool floating = false;
    long long i = 0;
    long double d = 0;
    ConstObjectPtr obj;
    bool pointer = false;
    std::string global;   // a global object being built, named by this slot
};

// A class's layout as laid, which Parser::completeClass finishes: the parser's from the body it read, a class door's from its read.
struct ClassLaidOut {
    std::vector<Member> members;
    long long totalBits = 0;
    int size = 1, align = 1;
    bool endsZero = false, leadsZero = false, dependentLaid = false, dependentBase = false;
    std::vector<Type::EmptyAt> empties;
};

// The non-virtual bases as Parser::layBases lays them, in lay order: their members handed down, each one's offset, the
// empty subobjects, and the cursor and flags the class's own members go on from.
struct BasesLaid {
    std::vector<Member> members;
    std::vector<int> at;
    std::vector<Type::EmptyAt> empties;
    long long bitCursor = 0, sizeFloor = 0;
    int widest = 1;
    bool endsZero = false, leadsZero = false;
};

// A member function body written inside the class, held until the class closes.
// `start` is the token the whole declaration begins at, so the replay re-reads the
// return type and parameters too rather than trying to reconstruct them.
struct PendingBody {
    std::string tag;
    std::size_t start;
    // The class's name **as the source wrote it**, which is not the tag for a specialization.
    std::string local;
    // The function table's key for the member this body belongs to.
    std::string key;
    // **And which overload under that key**, because a constructor shares its key with every other constructor of the class.
    std::size_t which;
    // **A friend defined inside the class is not a member of it.**
    bool freeFunction = false;
    static std::size_t npos() { return (std::size_t)-1; }

    // C++11 has no aggregate with a member initialiser, so the braces call this.
    PendingBody(std::string tag = std::string(), std::size_t start = 0,
                std::string local = std::string(), std::string key = std::string(),
                std::size_t which = 0)
        : tag(std::move(tag)), start(start), local(std::move(local)), key(std::move(key)),
          which(which) {}
};

// One specialization that has been asked for. The body is not written where the
// call is, so the request is recorded and the definitions are replayed afterwards.
struct Specialization {
    std::string key;                    // "twice<int>", and the table key
    std::string name;                   // "twice"
    std::string display;                // "ns::twice<int>": what a debugger shows for it (1.29)
    std::string symbol;
    const Type *fn = nullptr;           // the substituted signature
    std::vector<const Type *> binding;  // by parameter index
    std::vector<long long> values;      // non-type arguments, same index
    Packs packs;   // same index again
    std::size_t start = 0;              // the template's own tokens
    std::size_t pos = 0;                // where it was first asked for
    // How many replayed bodies deep the request came from: one more than the specialization whose
    // body asked for this one, 1 from the program itself - bounded by kMaxNesting (2026-10-21, fix 5).
    int depth = 1;
    bool emitted = false;
    // A class specialization instead of a function one.
    bool isClass = false;
    // Written out rather than made, so there are no parameters to bind and no primary template to replay.
    bool explicitly = false;
    // The partial specialization it is from, by its place, else -1: only the out-of-line members naming it are its (A16).
    int partial = -1;
    // The parameters `binding` and `values` are for. Usually the
    // template's own; for a partial specialization they are its.
    std::vector<TemplateParam> params;
    std::vector<PendingBody> bodies;
    // Out-of-line definitions already turned into keys for this tag. They are
    // replayed through topLevel and not replayInlineBodies: the tokens carry
    // `Box<T>::get`, so the qualifier is written and the ordinary path reads it.
    struct Outside {
        std::size_t start = 0;
        std::string key;
    };
    std::vector<Outside> outside;
    // Which of the class template's out-of-line definitions have been replayed for
    // this specialization. Not a count: the list can grow after the class is made,
    // a definition being writable further down the file than the first use.
    std::vector<bool> outsideDone;
};

}   // namespace sema
