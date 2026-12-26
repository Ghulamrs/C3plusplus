#pragma once

// **sema::Templates, out of the parser in place** - M2 step 1, doc-cxx3/M2-PLAN.md. Its functions moved here
// whole; they still read the parser's state through p_, and the state follows in a later commit.

#include "Entities.h"
#include "../Ast.h"
#include "../Lexer.h"
#include "../Type.h"
#include "../syntax/SyntaxId.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

class Parser;
namespace syntax { class Tree; }

namespace sema {

struct RankedArgument;

class Templates {
public:
    explicit Templates(Parser &p) : p_(p) {}

    // cx-m87cf: a default argument under a call's callee, its parts operands first: the literal's node the read wrote, the value
    // folded and its type, or (`op` not 0) an operator over the parts before it: `-` of `unary` over one, `(` a cast to `type`,
    // `@` a call of the symbol `called` over the last `value`, `literal` its name; `#` a temporary of class `type` over them.
    struct DefaultPart { syntax::NodeId literal; long long value; const Type *type; char op; bool unary; std::string called; std::size_t at;     // `at`: where it is written
                         DefaultPart() : value(0), type(nullptr), op(0), unary(false), at(0) {} };
    bool defaultFromRead(const Signature &f, const Type *param, std::size_t at, std::vector<DefaultPart> *out, std::string *why);

    // Every overload that deduces against these argument types is instantiated, a substitution failure dropping it;
    // `written` an explicit list's types ([temp.arg.explicit]/3), `made` each specialization's symbol.
    void instantiateViableTemplates(const std::vector<TemplateDecl> &overloads,
                                    const std::vector<const Type *> &argTypes, std::size_t pos,
                                    const std::vector<const Type *> *written = nullptr, std::vector<std::string> *made = nullptr,
                                    const std::vector<long long> *writtenValues = nullptr);
    // The function templates a call of `name` names, [basic.lookup.qual] and [basic.lookup.unqual]:
    // the nearest namespace declaring one - or the one a qualifier names - in `*ns`; else every one.
    // A `scope` is the namespace a qualifier resolved to, absolute: `m` for `m::twice(2)`.
    bool functionHidesTemplates(const std::string &name) const;
    std::vector<TemplateDecl> templatesNamed(const std::string &name, const std::string &scope,
                                             std::string *ns) const;
    // functionTemplateOf for a function, else the class template of its name; null for none.
    const TemplateDecl *templateOf(const Specialization &sp) const;
    // [over.match.oper]/3: the non-member operator templates unqualified lookup or the operands' ADL reaches.
    std::vector<TemplateDecl> operatorTemplates(const std::string &name, const std::vector<const Type *> &operands) const;
    // The same, for a member function template of `cls`.
    void instantiateViableMemberTemplates(const Type *cls,
                                          const std::string &name,
                                          const std::vector<const Type *> &argTypes,
                                          std::size_t pos);
    // The same by the table's own key - "CMatrix<3,3>::CMatrix<3,3>" for a constructor template.
    void instantiateViableMemberTemplatesUnder(const std::string &key,
                                               const std::vector<const Type *> &argTypes,
                                               std::size_t pos);
    // Every constructor template of `cls` that deduces from these argument types,
    // instantiated so the constructor set that is then resolved holds it.
    void instantiateConstructorTemplates(const Type *cls,
                                         const std::vector<const Type *> &argTypes,
                                         std::size_t pos);
    void instantiateConstructorTemplates(const Type *cls,
                                         const std::vector<ExprPtr> &args, std::size_t pos);
    void replayMemberTemplate(const TemplateDecl &mt, const std::string &display, const std::string &key,
                              const std::vector<TemplateArg> &args, const Type *patternFn, bool declOnly);
    const Signature *instantiateMemberTemplate(
        const TemplateDecl &mt, const std::vector<const Type *> &binding,
        const std::vector<long long> &values,
        const std::vector<TemplateArg> &args, std::size_t pos);
    // Its definition reached: the bodies owed by specializations a call made from the declaration alone.
    void definedOutOfLine(const TemplateDecl &mt);
    // `Box<int, 3>` where a type was expected.
    const Type *instantiateClass(const TemplateDecl &decl, std::size_t pos);
    void instantiatePending();
    // Past kMaxNesting bodies deep, a specialization asked for from inside another's body is refused.
    void refuseInstantiationDepth(const std::string &name, int depth, std::size_t pos) const;
    bool memberIsUsed(const std::string &key) const;
    // "twice<int>" - the table key and what the diagnostics call it.
    std::string specializationKey(const std::string &name,
                                  const std::vector<TemplateArg> &args) const;
    // `packs` is indexed like the others and read only for a parameter that
    // is one; everything else ignores it.
    void bindTemplateParameters(const std::vector<TemplateParam> &params,
                                const std::vector<const Type *> &binding,
                                const std::vector<long long> &values,
                                const Packs &packs,
                                std::vector<Shadow> *undo);
    // [temp.deduct.type] rather than [temp.deduct.call]: this matches a template
    // *argument* against a pattern, where nothing decays and nothing may differ.
    // Deduction from a call is looser, because a conversion may still bridge it.
    bool matchPattern(const Type *pattern, const Type *arg,
                      std::vector<const Type *> *binding,
                      std::string *why, Packs *packs = nullptr, std::vector<long long> *values = nullptr) const;
    bool matchFunctionParams(const Type *pattern, const Type *arg, std::vector<const Type *> *binding,
                             std::vector<long long> *values, std::string *why, Packs *packs, bool deduce) const;
    // The partial specialization these arguments ask for, or npos for none.
    // Refuses by name where two match and neither is more specialized.
    std::size_t choosePartial(const TemplateDecl &decl,
                              const std::vector<TemplateArg> &args,
                              std::vector<const Type *> *binding,
                              std::vector<long long> *values,
                              Packs *packs,
                              std::size_t pos);
    // [temp.class.order]: whether one pattern is at least as specialized as
    // another, which is asked by matching each against the other.
    bool atLeastAsSpecialized(const TemplateDecl::Partial &a,
                              const TemplateDecl::Partial &b) const;
    bool moreSpecialized(const TemplateDecl::Partial &a,
                         const TemplateDecl::Partial &b) const;
    // The partial an out-of-line member's qualifier names, by the list read for it; -1 where it is the primary's.
    int partialNamed(const TemplateDecl &decl, const TemplateDecl::Partial &named) const;
    int partialNamed(const TemplateDecl &decl, const std::vector<TemplateParam> &params, const std::vector<TemplateArg> &args) const;
    static bool mentionsPackExpansion(const Type *t);
    // `Box<T *>` after `template <class T> struct` - the argument list of a
    // partial specialization, read as patterns.
    void partialArguments(TemplateDecl::Partial *ps,
                          const std::vector<TemplateParam> &primary);
    void unbindTemplateParameters(const std::vector<Shadow> &undo);
    // Deduction: the arguments worked out from the call rather than written.
    // Answers false and fills `why` when some parameter cannot be deduced.
    bool deduceTemplateArguments(const TemplateDecl &decl,
                                 const std::vector<const Type *> &argTypes,
                                 std::vector<const Type *> *binding,
                                 std::vector<long long> *values,
                                 Packs *packs,
                                 std::string *why, std::size_t explicitCount = 0);
    // `values` receives a deduced non-type argument (the 3 in V<3>); null where only type parameters occur.
    // `nested`: inside a template-id an argument is matched as it is - no decay, and a cv-qualifier the pattern
    // does not write is deduced ([temp.deduct.type]/8: `It<C, V>` against `It<S, const int>` is V = const int).
    bool deduceOne(const Type *pattern, const Type *arg,
                   std::vector<const Type *> *binding,
                   std::vector<long long> *values, std::string *why,
                   Packs *packs = nullptr, bool nested = false) const;
    // An argument's type for deduction: an lvalue of type U goes as `U &` ([temp.deduct.call]/3).
    const Type *deductionArgType(const Expr &e) const;
    // Is this pattern parameter `T &&` with T a bare template parameter - a forwarding reference?
    static bool forwardingReference(const Type *pattern);
    bool argumentFits(const Type *pt, long long v) const;     // an integer argument not narrowed to its parameter
    void checkNonTypeArgument(const Type *pt, long long v, std::size_t argPos) const;
    // ---- Rung 7.1: `auto` ----
    // [dcl.spec.auto] deduces a variable's `auto` **as if by template argument deduction
    // from a call**, so deduceOne does the work and Kind::Deduced stands in.
    static bool mentionsDeduced(const Type *t);
    const Type *substituteDeduced(const Type *t, const Type *with);
    // The same deduction against a type already in hand, for a `for` whose
    // initialiser is built rather than written.
    const Type *deduceAutoFrom(const Type *declared, const Type *from,
                               const std::string &name, std::size_t pos);
    // The template a specialization is of, as a binding: its stand-in, or a pattern's own parameter.
    const Type *templateOf(const Type *spec) const;
    // [temp.arg.template]/3 as clang applies it under -std=c++11: whether a template with
    // parameters `arg` can take the argument list the parameter's own list `param` forms.
    static bool templateTemplateMatches(const std::vector<TemplateParam> &param,
                                        const std::vector<TemplateParam> &arg, std::string *why,
                                        std::size_t *at);
    // The argument list a deduction's binding amounts to, one TemplateArg per parameter.
    std::vector<TemplateArg> argumentsFromBinding(const std::vector<TemplateParam> &params,
                                                  const std::vector<const Type *> &binding,
                                                  const std::vector<long long> &values,
                                                  const Packs &packs) const;
    void requireDeducibleAfterPack(const TemplateDecl &decl, const Type *fn);
    void instantiateViableMemberTemplate(const TemplateDecl &mt,
                                         const std::vector<const Type *> &argTypes, std::size_t pos);
    bool deducesUnderClass(const TemplateDecl &mt, const std::vector<const Type *> &argTypes, std::vector<const Type *> *binding,
                           std::vector<long long> *values, Packs *packs, std::string *why);
    bool deduceFromArgument(const Type *param, const Type *arg, std::vector<const Type *> *binding,
                            std::vector<long long> *values, std::string *why, Packs *packs = nullptr);

    std::map<std::string, TemplateDecl> templates_;
    // **Function templates overload; class templates do not.**
    std::map<std::string, std::vector<TemplateDecl> > fnTemplates_;
    // Member function templates by "<ownerTag>::<member>", every one of a name (operator* twice).
    std::map<std::string, std::vector<TemplateDecl> > memberTemplates_;

    std::vector<Specialization> specializations_;
    // M8.1: a class a read held and then needed the members of is made where the read's declaration stands ([temp.inst]/1),
    // and seated among the replays where the program first asks - what its making made, in the order it made it.
    struct Held { TemplateDecl decl; std::vector<const Type *> binding; std::vector<long long> values; std::vector<TemplateArg> args; Packs packs; std::size_t pos; };
    struct Seat { std::size_t index; std::string key; std::size_t fnFrom, fnTo; };
    std::map<const Type *, Held> held_;
    mutable std::vector<const Type *> wanted_;
    std::map<std::string, std::vector<Seat> > seat_;
    std::vector<Seat> seatLog_;
    bool making_ = false;
    std::size_t reseated_ = 0;     // specializations seated again at the program's first ask (asked)
    void want(const Type *held) const { wanted_.push_back(held); }
    bool makeWanted();
    void asked(const std::string &key, std::size_t pos);
    void noteMade(const std::string &key, std::size_t from, std::size_t fnFrom = static_cast<std::size_t>(-1));
    // Each function such a class declared, seated where the program asked: the order implicit members are defined in.
    std::map<std::size_t, std::size_t> fnSeat_;
    std::vector<std::size_t> seatedOrder(std::size_t n) const;
    const Type *makeClass(const TemplateDecl &decl, const std::string &tag, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                          const std::vector<TemplateArg> &args, const Packs &packs, std::size_t pos);
    const Type *heldForRead(const TemplateDecl &decl, const std::string &tag, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                            const std::vector<TemplateArg> &args, const Packs &packs, std::size_t pos);

    // **The census of the doors** (M8.0): what each instantiation was, counted where it is made; CXX1_TEMPLATE_CENSUS prints it.
    enum Door { FunctionBody, ClassBody, MemberBody, MemberTemplate, DependentBase, SfinaeTrial, SfinaeFailed, AliasId,
                ConstexprAhead, BySubstitution, Doors };
    void count(Door d, std::size_t n = 1) { census_[d] += static_cast<long>(n); }
    std::string censusLine() const;
    // M8.4 slice 4a: a door with no reason line counted by why it falls back, "<door>: <why>" - each door's sum its count.
    mutable std::map<std::string, long> fallbackCensus_;               // mutable: the class door's list (`idUnder`) is const
    mutable long deducedDefaults_ = 0;
    void countWhy(Door d, const std::string &why);
    void countDefault(const TemplateParam &p, bool deduced) const;     // a default template argument replayed, by kind
    // R2, slice 4b: a type default made by the kernel from its declaration's read (null: replayed, the reason counted), and
    // under the check held against its replay; `defaultMade_` the last default's way, `defaultReport_` by reason. 4c: a value's
    // (into `value`, its type as declared) and a template's too.
    const Type *defaultMade(const TemplateDecl &decl, std::size_t i, const std::vector<const Type *> &binding,
                            const std::vector<long long> &values, long long *value);
    bool defaultHeld(const TemplateParam &p, const Type *made, const Type *replayed, long long value, long long replayedValue);
    mutable bool defaultMade_ = false;
    std::string defaultFailure_;     // 4c: the kernel's answer that the default does not substitute, in the replay's words
    mutable std::map<std::string, long> defaultReport_;
    void countAhead(const std::string &tag, bool constructor, bool made);     // constexpr-ahead, by whether its class was made; made: a member body
    // R5, cx-m87x: empty = made, `node` its return's operand, which madeCall folds at each call and converts to `returned`
    std::string constexprMade(const PendingBody &body, const std::string &symbol, syntax::NodeId *node, const Type **returned) const;
    bool madeCall(const ConstexprFn &fn, const std::vector<ConstexprSlot> &frame, long long *out, long double *floating) const;
    // cx-m87aa: a made constexpr constructor - its read, its Bound's symbol, its class, each parameter's serial to its frame slot.
    struct MadeCtor { syntax::NodeId node; std::string bound; const Type *cls; std::map<int, int> params; };
    std::map<std::string, MadeCtor> madeCtors_;
    void madeKept(const std::string &symbol, syntax::NodeId read, const std::string &tag, const std::vector<int> &slots);
    bool madeSteps(const MadeCtor &c, const std::vector<ConstexprSlot> *frame) const;     // null frame: the shape's question
    bool madeConstructs(const std::string &symbol, const std::vector<ConstexprSlot> &frame) const;     // true for one not made
    void aheadShaped(const Specialization &sp, const PendingBody &body);     // R5: a constexpr-ahead body typed as the batch types it
    std::string aheadWhy_;     // why aheadShaped left the body to its replay, for countAhead
    std::string trialShape(const TemplateDecl &decl, bool defaulted) const;
    std::set<std::size_t> memberTemplateRead_;                         // a member template's body the read read, by `afterParams`
    std::string memberTemplateWhy_;     // why madeMemberTemplate replays it, the door's count
    std::size_t memberTemplateWhich_ = static_cast<std::size_t>(-1);     // the declaration a replayed member template defines, made from its read
    // R0 (D5, D7): each parser re-entry under a binding, a bind or a jump of `p_.at_`, read or instantiation, by the door
    // DoorAt names; an instantiation's bind kept by its template's site. Counts only, printed under -templates=subst.
    mutable const char *door_ = nullptr;
    struct DoorAt {
        const Templates *t; const char *was;
        DoorAt(const Templates *of, const char *door) : t(of), was(of->door_) { of->door_ = door; }
        ~DoorAt() { t->door_ = was; }
    };
    // R5-d step 3: a body's requested trials (requestCall), by template and deduced binding - counted there, not again in its replay.
    typedef std::map<std::pair<std::pair<std::size_t, std::vector<const Type *> >, std::vector<long long> >, int> Trials;
    Trials *asked_ = nullptr;
    bool requesting_ = false;
    bool trialAgain(std::size_t start, const std::vector<const Type *> &binding, const std::vector<long long> &values);
    mutable std::map<std::string, long> reentries_;
    mutable std::map<std::size_t, std::set<std::string> > reenteredAt_;
    void reentered(const char *what, bool standIn = false, std::size_t site = static_cast<std::size_t>(-1)) const;
    // cx-m87bz: the classes made from their read, nested ones too, and each time the parser is sent back into a template's tokens
    // for a part of one (or of a function template's specialization), by why: a count of its own, no part of falling back.
    std::set<std::string> fromReadTags_;
    mutable std::map<std::string, long> readAgain_;
    bool madeClass(const Type *cls) const;
    void readsAgain(const std::string &why) const;
    // cx-m87cb: a function template's specialization already made, found by its template, its pattern and its arguments: no signature is
    // read to spell its key. Each index is `signatureKeys_`'s; `signatureKnown_` counts what it answered, by who asked.
    typedef std::pair<std::pair<std::size_t, std::vector<const Type *> >, std::vector<long long> > TrialKey;
    Trials signatureAt_;
    std::vector<std::string> signatureKeys_;
    std::map<std::string, long> signatureKnown_;
    TrialKey signatureAsked(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values, const Packs &packs) const;
    const Signature *signatureKnown(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                                    const Packs &packs, std::size_t pos, const char *asker);
    void signatureMade(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                       const Packs &packs, const std::string &key);
    // cx-m87cb: the signature a call's written list or an explicit specialization asks for, substituted from the pattern as a
    // trial's is; null where the tokens are read, `calledWhy_` saying why. `failed`: [temp.deduct]/8, the trial's words.
    const Type *calledSignature(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                                const Packs &packs, std::size_t pos, std::string *failed);
    std::string calledWhy_;
    // Under -check=templates the tokens are read all the same: what they gave (`read`, or null and the failure's words) beside it.
    void calledHeld(const TemplateDecl &decl, const Type *formed, const std::string &failed, const Signature *read, const std::string &why);
    std::map<std::string, long> calledReport_;
    // [dcl.fct]/5, [dcl.ref]/5, [dcl.ptr]/4, [dcl.array]/1: what the declarator adjusts or refuses in a type substitution put together.
    static const char *declaratorsOwn(const Type *t, bool member = false);
    // **-check=templates** (M8.1): each body a door replays after node `mark`, held against the first read; the read itself is always made.
    bool checkBodies_ = false;
    void holdBodies(std::size_t mark);
    // A function template's definition read once in pattern mode where it is declared; at the unit's end, held against its first replay.
    // The class doors read the same way, with no flag since commit 5: `which` is the out-of-line member or the partial.
    enum ReadDoor { ReadFunction, ReadClass, ReadOutOfLine, ReadPartial, ReadAlias, ReadMember, ReadDoors };
    void readDeclaration(const TemplateDecl &decl, ReadDoor door = ReadFunction, std::size_t which = 0);
    void tallyRead(ReadDoor door, std::size_t mark, std::string why, bool wantsBody, std::size_t at);
    // The class door's member templates, each read over its own parameters numbered past the class's `outer`.
    void readMemberTemplates(const std::string &readTag, std::size_t outer, Program *pattern, bool keep);
    void readMemberTemplate(const TemplateDecl &mt, std::size_t outer, Program *pattern, bool keep, const Packs *members, std::size_t key);
    void readMemberTemplateLengths(const TemplateDecl &mt, std::size_t outer, Program *pattern, bool keep);
    // A class template's member template over one type pack of its own, read for each length below this as readArity reads a function's.
    static const std::size_t ownPackLengths = 5;
    static std::size_t ownPack(const TemplateDecl &mt);
    // A class's own member templates, once the class is complete: each read as a function template is.
    void readMemberTemplatesOf(const std::string &tag);
    std::vector<TemplateDecl> memberTemplatesUnder(const std::string &tag) const;
    const Type *readClassBody(const TemplateDecl &decl, const std::string &tag, bool partial, std::size_t start,
                              const std::vector<TemplateArg> &args, const std::vector<TemplateParam> &useParams,
                              const std::vector<const Type *> &useBinding, const std::vector<long long> &useValues,
                              const Packs &packs, std::vector<PendingBody> *bodies, std::vector<Shadow> *kept,
                              const Type *bound = nullptr);     // bound: the class door's read, only bound to (cx-m86f)
    std::map<std::string, const Type *> readPattern_;
    bool readsClass(const Type *t) const { for (const std::pair<const std::string, const Type *> &p : readPattern_) if (p.second == t) return true; return false; }
    mutable std::vector<Type *> readShallow_;     // shallowId's, const where the kernel asks
    struct ReadId { std::string name; std::vector<TemplateArg> args; std::string ns; };
    std::map<std::size_t, std::vector<Type *> > readClassIds_;     // a class door's read's own, by its key: an out-of-line member's read puts them back
    std::map<const Type *, ReadId> readIds_;     // a shallow class the read's end cleared: its template-id, for the class door
    std::string readingTag_, readingRead_;      // the class door's class while its body is read: `C<$T0>` and its read's tag
    std::size_t readSerial_ = 0;
    bool classDoor_ = false;
    void holdDeclarations();
    std::vector<syntax::NodeId> declRead_[ReadDoors];
    std::string bodiesReport() const;
    void settleApart();     // -check=templates: the used-apart uses no other body of the unit marks, failed
    // M8.2 (off by default): -templates=subst or CXX1_TEMPLATE_SUBST.
    bool substitute_ = false;
    std::set<std::string> replayed_;     // by symbol: a body kept on the replay, its made form outside the lowering (Driver::compile)
    // A specialization's binding as types: each of `from` (the pattern's parameters) is `to`; `values`, a class's by index, bound `T a[N]`.
    // `bounds`: a data member's first bound over the values (`T a[N + 1]`), folded by classShape, by the member's name; packs: by parameter, or none.
    struct FoldLeaf { virtual ~FoldLeaf() {} virtual bool leaf(const DepExpr *e, long long *out) const = 0;     // 4d: a size, a static
                      virtual bool typed(const DepExpr *, long long *) const { return false; }     // cx-m87n: the whole value in its operands' types
                      virtual bool fits(const Type *, long long) const { return true; } };     // and whether its parameter's type holds it
    struct Substituted { std::vector<const Type *> from, to; std::vector<long long> values; std::map<std::string, long long> bounds; Packs packs;
                         std::map<int, std::string> templates;     // a template template parameter's index: the template bound
                         std::vector<std::pair<const Type *, const Type *> > needed;     // ids its door made at first need: the map's
                         std::vector<const Type *> valueTypes;     // 3R-h: a class value parameter's declared type, by index
                         std::map<std::uint32_t, std::size_t> packSizes;     // a function read's `sizeof...(Ns)` of a value pack: its length
                         std::map<int, long long> members;     // a value pack's stand-ins in readArity's read, by index: each one's value
                         std::map<std::uint32_t, const Type *> sizes;     // cx-m87l: a body's `sizeof`s, by node (sizesUnder)
                         const FoldLeaf *leaf = nullptr;
                         bool written = false;     // cx-m87at: a body's, whose read lost no stand-in: a value an id writes is the program's
                         std::size_t readShift = 0; };     // R5-o: its member bodies read at a pack length's key (classArity)     // 3R-f: the id step's values folded through it (foldArg's `wide`)
    // cx-m87o: a read class's enumerator `whole` (`B<$P0>$read1::k`) in the class `s` binds it to, null for none; its value, 0 to int's end.
    const EnumConst *enumeratorHeld(const Substituted &s, const std::string &whole) const;
    bool enumeratorMade(const Substituted &s, const std::string &code, long long *out) const;
    bool sizeMade(const Substituted &s, const Type *t, long long *out) const;     // cx-m87u: `sizeof(T)` in a local's bound
    bool boundFolded(const Substituted &s, const DepExpr *e, long long *out) const;     // a local's bound, above 0
    // R2, slice 4d: a value trial's ids, their value arguments folded under the deduced binding (`keys`: each id's, all folded; else
    // none and why counted); under the check held against the replay's ids after it (`replayed`: it succeeded). Counted in `valueReport_`.
    void valueTrial(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                    const Packs &packs, std::size_t pos, std::vector<std::string> *keys, bool ownLayer = false);
    void valueHeld(const std::vector<std::string> &keys, bool replayed);
    std::map<std::string, long> valueReport_;
    const char *trialSubstituted(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                                 const Packs &packs, Substituted *s, bool ownLayer = false);
    std::map<std::size_t, const Type *> readAlias_;     // cx-m87k: an alias template's type-id as its own read typed it, by aliasAt
    const Type *aliasUnder(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                           const std::vector<TemplateArg> &args, const Packs &packs, std::size_t pos);
    // 4e: a function template's types-alone signature under the deduced binding through the kernel: the replay's words where a
    // complete class it carries lacks the member type named or a qualifier is no class (the candidate drops), else empty; `sfinaeReport_`.
    // `formed`: the whole signature substituted where it forms (the candidate declared from it), else null.
    bool fitFails(const TemplateDecl &mt, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                  const Packs &packs, std::size_t pos);
    std::string sfinaeSubstituted(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                                  const Packs &packs, std::size_t pos, const Type **formed);
    const char *formedWhy(const TemplateDecl &decl, const Type *fn) const;     // why a formed one is still read again, or null
    std::string trialKind(const Type *e) const;     // the kind of the leaf the kernel did not carry, the census's split
    bool madeAtUse(const Type *e) const;     // a not-carried leaf the trial asks again At the use
    // 4f: a return `decltype` of a member call the binding types (its one public member function's return), or why not.
    const char *decltypeUnder(const Substituted &s, const Type *fn, const Type *leaf, std::size_t pos, const Type **out);
    const char *memberTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out);     // `t.f()`, `t.x`
    const char *builtTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out);
    const char *scalarTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out);     // a prvalue's
    const char *lvalueTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out);     // an lvalue's
    const char *staticTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out);     // `T::f()`, `T::v`
    const char *memberDeclared(const Type *cls, const std::string &name, const Type **out) const;     // `decltype(t.x)`
    const char *freeTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out);     // `f(t)`, one function
    bool valueInitialised(const Type *cls) const;     // `C()` well-formed as a prvalue
    bool noDefaultConstructor(const Type *cls) const;
    const TemplateDecl *trialDecl_ = nullptr;    // cx-m87n: the template whose signature signatureUnder forms, for its scope
    // cx-m87n: an integer constant over the parameters in its operands' own types, wrapped or refused as the evaluator does; its type.
    const Type *foldTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const FoldLeaf &wide, long long *out);
    void signatureNeeded(syntax::NodeId read, Substituted *s);     // cx-m87n: a body's parameter and return types asked first, as the trial formed them
    std::string formedHeld(const TemplateDecl &decl, const Type *formed, const Signature &read) const;     // -check=templates' line
    std::map<std::string, long> sfinaeReport_;
    bool idUnder(const Substituted &s, const Type *e, std::string *name, std::vector<TemplateArg> *args) const;     // `$TT<i>` renamed, its list laid
    std::map<std::string, TemplateDecl>::const_iterator aliasedClass(const TemplateDecl &alias) const;     // `using A = B<T>;`'s B
    // **R1's kernel** (D6): `t` under `s`, total - `why` names the first part `s` cannot carry, empty when it carries all; `type` is
    // then the carried parts substituted and `at` the part that failed. A class template-id: `s`'s own map (Mapped), the
    // program's by its key (Declared; Keyed the map first, under every declarator), or made through makeClass (Made, non-const).
    struct Substitution { const Type *type; const char *why; const Type *at; bool carried() const { return why == nullptr; } };
    enum Ids { Mapped, Declared, Made, Keyed, Pattern };     // Pattern: an id over a member template's own parameters a shallow one
    Substitution substitute(const Substituted &s, const Type *t, Ids ids = Mapped) const;
    struct At { std::size_t pos; };
    Substitution substitute(const Substituted &s, const Type *t, At at);     // Made, at `at.pos`
    Substitution need(const Substituted &s, const Type *t);     // a door's: Made at first need, at `p_.at_`
    Substitution substituteIn(const Substituted &s, const Type *t, Ids ids, Templates *maker, std::size_t pos) const;
    Substitution specializationIn(const Substituted &s, const Type *o, Templates *maker, std::size_t pos, bool pattern = false) const;     // the id step
    const Type *shallowId(const TemplateDecl &decl, const std::string &tag, const std::vector<TemplateArg> &args) const;     // a pattern's id
    bool overReadLocal(const std::vector<TemplateArg> &args) const;
    bool readLocalMade(const Substituted &s, const Type *t) const;
    const Type *nestedMade(const Substituted &s, const Type *read) const;     // a read's nested class, as its made enclosing names it
    bool listedExactly(const Type *cls, const std::vector<const Type *> &argTypes) const;
    bool readAggregate(syntax::NodeId call, const Type *cls, const Type *made);
    bool listConstructed(const Type *cls) const;
    bool plainUnder(const Substituted &s, const Member &m) const;
    std::string localClassesMade(syntax::NodeId body, std::size_t which, const std::vector<FrameEvent> &steps, Substituted *s,
                                 std::vector<PendingBody> *closures);
    bool patternArgs(const Substituted &s, std::vector<TemplateArg> *args, std::size_t pos) const;     // a member template's own, renumbered
    const DepExpr *exprPattern(const Substituted &s, const DepExpr *e, std::size_t pos) const;     // a value over both layers, or null
    Templates *patternMaker_ = nullptr;     // templatesFromRead's, while a pattern's parameter-free ids are made (at patternAt_)
    std::size_t patternAt_ = 0;
    bool argsUnder(const Substituted &s, const Type *o, const std::string &name, std::vector<TemplateArg> *args, Templates *maker = nullptr,
                   std::size_t pos = static_cast<std::size_t>(-1)) const;
    const Type *makeId(const std::string &name, const std::vector<TemplateArg> &args, std::size_t pos, bool *made);     // looked up, or made
    const Type *dataUnder(const Substituted &s, const Member &m) const;     // a read data member's type under `s`, its bound too
    struct Substitutions { std::vector<const Type *> types; const char *why; const Type *at; };
    Substitutions substitute(const Substituted &s, const std::vector<const Type *> &params) const;     // `Args...` one per member
    Substitutions substitute(const Substituted &s, const std::vector<const Type *> &params, At at);     // Made, at `at.pos`
    Substitutions substituteList(const Substituted &s, const std::vector<const Type *> &params, Templates *maker, std::size_t pos,
                                 Ids below = Mapped) const;
    Substitutions need(const Substituted &s, const std::vector<const Type *> &params);     // the list form's, the same
    std::vector<const Type *> writtenUnder(const Substituted &s, const Signature &a) const;
    // cx-m87bd: the parameters of `formed`, `decl`'s signature under `binding`, as written: left where Linkage::manglingType reads them.
    void writtenFormed(const TemplateDecl &decl, const Type *formed, const std::vector<const Type *> &binding);
    bool argUnder(const Substituted &s, TemplateArg *a, bool bound, Templates *maker = nullptr,     // one of argsUnder's: a pack
                  std::size_t pos = static_cast<std::size_t>(-1)) const;                             // (`X<Ts...>`) expanded
    bool argTypeUnder(const Substituted &s, const Type **t, Templates *maker, std::size_t pos) const;     // Made: false if not carried
    const Type *carriedId(const Substituted &s, const Type *e, const Substituted *early) const;
    const Type *valueUnder(const Substituted &s, const Type *t) const;      // an expression's: a reference reads as its referent
    std::pair<const Type *, bool> castUnder(const Substituted &s, const std::pair<const Type *, bool> &read) const;
    std::pair<TypeId, bool> castRecord(std::uint32_t id, const std::string &binding) const;     // a node's cast, under `binding`
    bool recordsOperand(syntax::NodeId cast, const Type *v, const Type *to) const;     // a cast made with its operand's record
    const Type *valueInitScalar(syntax::NodeId id, const Type *to) const;     // R5-b: `T()`'s scalar type, whose zero it is, or null
    bool valueInitClass(syntax::NodeId id, const Substituted &s, std::size_t *chosen, std::string *why);     // R5-b: a class's `T()`
    // **M8.2**: a specialization's types and its non-type arguments' values by parameter index; a pack replays by name.
    struct Binding { std::vector<TypeId> types; std::vector<long long> values; };
    // Specialization `i` built from its template's body read at the declaration, under `b`; false with `why` the reason it replays.
    bool instantiate(std::size_t i, const Binding &b, std::string *why);
    // R5-i: a made `delete p` of a class (its destructor by symbol or deleting slot), or (placed) a program-allocated `new (p) T`,
    // a class's by `ctor` (its type with `T *` first) or by its bytes; zero: `new (p) T()` zeroes it first (an implicit `ctor`'s).
    // symbol and operand: heldDelete's, the operator delete of a delete the read typed void and the member it frees
    typedef std::map<std::uint32_t, std::pair<std::size_t, const Type *> > Copies;     // a by-value argument's move constructor and class, by its node
    struct Deleted { const Type *made = nullptr, *dtorSig = nullptr, *ctorSig = nullptr; std::string dtor, ctor, symbol, vectorLoop; int dslot = -1, cookie = 0; std::uint32_t operand = 0;
                     bool placed = false, bytes = false, guarded = false, zero = false;
                     std::size_t defaulted = static_cast<std::size_t>(-1); };
    std::string literalShape(syntax::NodeId id) const;     // R5-l's census: a refused sizeof's or literal's form
    const Type *sizedUnder(const Substituted &s, syntax::NodeId id) const;     // R5-l: a dependent sizeof's type, or null
    long long sizedWorth(const Substituted &s, syntax::NodeId id) const;     // its size, or an `alignof`'s alignment; 0 where sizedUnder is null
    void sizesUnder(syntax::NodeId body, const Type *own, Substituted *s);     // fills Substituted::sizes
    const Type *operandUnder(syntax::NodeId o, const Type *own, const Substituted &s);
    bool sizeBounds(syntax::NodeId id, const Type *t, const Substituted &s, std::vector<long long> *bounds) const;     // `T[N][2]`'s
    // The first thing a read body holds apart, or empty; `calls` takes each dependent-name call's function, by its node.
    std::string substShape(syntax::NodeId body, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                           std::map<std::uint32_t, const Type *> *members, std::map<std::uint32_t, std::pair<std::string, const Type *> > *assigns,
                           std::vector<syntax::NodeId> *requests, std::map<std::uint32_t, Deleted> *deletes,
                           std::map<std::uint32_t, std::size_t> *addresses);     // requests: calls a function template answers
    std::string scopedAddress(const std::pair<const Type *, std::string> &scope, const Substituted &s, std::size_t *chosen);
    const Type *boundObjectType(syntax::NodeId id, const Substituted &s, bool classBound, bool *unnamed);     // boundObject's class
    const Type *memberElement(syntax::NodeId member, const Substituted &s, const Type *of = nullptr) const;     // `o.p[i]`'s class, o of `of` or bound
    const Type *arrayElement(syntax::NodeId id, const Substituted &s);     // `a[i]`'s class, a an array of one
    const Type *autoLocalType(syntax::NodeId name, const Substituted &s, bool classBound);     // an `auto` local's, by its initialiser
    const Type *autoVarType(syntax::NodeId var, const Substituted &s, bool classBound);     // the same at its `var` (m8r5k47)
    const Type *elementVarType(const Type *declared, syntax::NodeId range, const Substituted &s);     // a range-for's `auto` variable's
    struct DynCast { std::string src, dst; int kind; };     // Parser::DynCastFacts
    std::string dynCastUnder(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                             const std::map<std::uint32_t, const Type *> &members, DynCast *out);
    const Type *returnedByFixed(syntax::NodeId call, const Substituted &s);     // `m.find(k)`'s, decayed, `m` of a class no binding changes
    const Type *autoFrameType(const FrameEvent &d, const Substituted &s);     // the same at a read frame's 'd'
    std::string boundAssign(syntax::NodeId id, const Substituted &s, bool classBound,
                            std::map<std::uint32_t, std::pair<std::string, const Type *> > *assigns, std::vector<std::uint32_t> *byCall);
    std::string assignOperator(const Type *cls, bool moved, bool constant, syntax::NodeId v, std::map<std::uint32_t, std::pair<std::string, const Type *> > *assigns);     // why `a = b` replays (R5-d)
    std::string boundOperator(syntax::NodeId id, const Substituted &s, bool classBound, std::map<std::uint32_t, std::size_t> *calls,
                              std::map<std::uint32_t, const Type *> *members);     // why `a == b` replays (R5-d)
    std::string boundUnary(syntax::NodeId id, const Substituted &s, bool classBound, std::map<std::uint32_t, std::size_t> *calls,
                           std::map<std::uint32_t, const Type *> *members);     // why `*a` replays (R5-d step 13)
    const Type *unaryResult(syntax::NodeId id, const Substituted &s, bool classBound);     // what `++a` returns, of a class (cx-mend11)
    const Type *derefAssigned(syntax::NodeId id, const Substituted &s, bool classBound, const std::map<std::uint32_t, std::size_t> &calls,
                              const std::map<std::uint32_t, const Type *> &members);     // `*it = v`'s class lvalue, v a scalar (cx-m87ao)
    std::string derefDeduced(syntax::NodeId id, const Substituted &s, bool classBound);     // DeducedCall: `*i == *j` asked once made (m8r5e67)
    std::string operatorOperands(syntax::NodeId id, const Substituted &s, bool classBound, std::vector<const Type *> *argTypes,
                                 bool *prvalue = nullptr, bool *leftPrvalue = nullptr);
    const Type *classPrvalue(syntax::NodeId id, const Substituted &s);     // `c.end()`'s class by value (R5-d step 16)
    const Type *prvaluePair(syntax::NodeId id, const Substituted &s);      // `c.find(k) == c.end()`'s one class (m8r5e25)
    std::string operatorChosen(const std::string &name, const Type *l, const Type *r, bool requested, std::size_t *chosen, bool *member,
                               bool rightPrvalue = false, bool leftPrvalue = false, bool selfRef = false, bool classResult = false);
    const Type *boundObjectClass(syntax::NodeId member, const Substituted &s) const;     // `o.m`'s class where `o` is of one bound
    const Type *fixedLvalueClass(syntax::NodeId id);     // an lvalue of a class no binding changes, its type
    const Type *fixedObjectClass(syntax::NodeId member) const;     // `o.m`'s class where no binding changes `o`'s type
    std::size_t thrownCopy(syntax::NodeId id) const;
    std::string thrownInfo(syntax::NodeId id, const Type *scalar);     // Microsoft's ThrowInfo for a made throw, finished in the unit; what keeps it, or nothing     // a throw's copy, the read's: its constructor; npos - 1 bytes; npos none
    std::size_t fixedTemporary(syntax::NodeId call) const;     // `E(a)`, E no binding changes: the read's constructor
    std::size_t fixedStaticCall(syntax::NodeId call) const;     // `C::f(a)`, C no binding changes: the read's function
    const Type *overReadObject(syntax::NodeId member, const Substituted &s);     // `a.m`'s, `a` of a class read over the parameters
    const Type *pointerCallee(syntax::NodeId call, const Substituted &s) const;     // `o.fp(x)`'s function type (R5, m8r5e16)
    // [expr.mptr.oper]: a dependent `o.*p` or `q->*p` and a call through one, typed under the binding: a data member's lvalue, or
    // the code pointer and the call's function type with `this` first, `pair` the pointer to member function itself (cx-m87t).
    struct Applied { const Type *type = nullptr, *pair = nullptr; };
    std::map<std::uint32_t, Applied> *appliedHeld_ = nullptr;     // the doors' Bound::applied, filled as substShape begins
    std::string memberPointersApplied(syntax::NodeId body, const Substituted &s);     // why the body replays, or empty
    bool appliedOnly(syntax::NodeId body, const Type *param) const;     // `param` named by such operands alone
    bool memberPointerUnder(syntax::NodeId id, const Substituted &s, Applied *out);
    bool memberPointerCalled(syntax::NodeId call, const Substituted &s, Applied *out);
    bool appliedTaken(syntax::NodeId at, const Substituted &s, const std::unordered_map<std::uint32_t, syntax::NodeId> &up);
    bool scalarTaken(const Type *from, const Type *to) const;     // a scalar converts with nothing the replay would refuse
    // [expr.cond]/7: `c ? p : 0` - the pointer arm's type when the other is a literal 0 or a nullptr_t, else null (m8r5e18).
    static const Type *pointerBesideNull(const syntax::Tree &st, syntax::NodeId cond, const Type *x, const Type *y);
    static bool zeroLiteral(const syntax::Tree &st, syntax::NodeId id);     // an integer literal whose value is 0
    const Type *memberObjectClass(syntax::NodeId member, const Substituted &s, syntax::NodeId *inner) const;     // `o.b.m`'s (R5-b)
    const Type *heldMemberObject(syntax::NodeId member, const Substituted &s) const;     // `m.f`, m a data member through implicit this
    const Type *thisObjectClass(syntax::NodeId member, const Substituted &s) const;     // `this->m`'s (R5-b)
    const Type *derefFunctor(syntax::NodeId callee, const Substituted &s);
    const Type *castObjectClass(syntax::NodeId member, const Substituted &s);     // `static_cast<N<V> *>(p)->m`'s, made at need (R5-b)
    bool constThisCast(syntax::NodeId member) const;     // `const_cast<C *>(this)->m` (m8r5e78)
    const Type *arrowObjectClass(syntax::NodeId member, const Substituted &s);
    const Type *arrowAnswer(const Type *c, syntax::NodeId o);    // `it->m` over a class's operator->, recorded
    const Type *reachedObjectClass(syntax::NodeId member, const Substituted &s, syntax::NodeId *inner);     // `x.v.w`, `it.at->w`
    const Type *namedObjectClass(syntax::NodeId member, const Substituted &s);    // `a.m` of `const pair<T1, T2> &a`, made at need
    const Type *memberOperand(syntax::NodeId id, const Substituted &s);    // `a.first` a binary operator binds by reference
    const char *memberObjectShape(syntax::NodeId member, const Substituted &s) const;     // a refused `o.m`'s object, for the census
    const char *accessShape(const Member &m, const Type *c, const Type *madeClass) const;     // a refused non-public `o.m`, by where it is named
    const char *elementShape(syntax::NodeId named, bool arrow, const Substituted &s) const;     // its `a[i]` or `*p` by `a`'s type
    const char *calleeShape(syntax::NodeId call, const Substituted &s) const;     // a refused call's callee, for the census (R5-c)
    std::string operatorShape(syntax::NodeId op, syntax::NodeId operand, const Substituted &s);     // for the census (R5-d)
    const Type *thisClass(syntax::NodeId thisNode, const Substituted &s) const;     // a `this` node's bound class (R5-b, R5-f)
    std::string ownSubscript(syntax::NodeId e, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                             std::map<std::uint32_t, const Type *> *members, const Type **result);     // `(*this)[i]`: "-" for no such
    std::string boundReturn(syntax::NodeId operand, const Substituted &s, bool classBound,
                            syntax::NodeId ret = syntax::NodeId());     // R5-f: `return e;` over a bound class
    const Type *bodyReturns_ = nullptr;     // the return type, under the binding, of the body substShape is asked of (R5-f)
    const std::vector<FrameEvent> *returnFrames_ = nullptr;     // R5-f (m8r5f4): the read's frame a copied return asks
    std::size_t bodyOpen_ = static_cast<std::size_t>(-1);     // the function door's body `{` while its walk runs, else -1
    const Type *readReturns_ = nullptr;     // that body's return type as the read declared it, before the binding
    std::string returnsCopied(syntax::NodeId body, const Substituted &s, std::vector<std::uint32_t> *operators);     // the function door's: why a by-value class replays
    bool valueInitCopied(syntax::NodeId e, const Substituted &s, const Type *cls);     // `T()` whose elided copy `cls` allows
    bool prvalueCopied(const Type *cls) const;     // the move or copy constructor a prvalue of `cls` takes, usable from anywhere
    const Signature *copyOrMove(const Type *cls, bool rvalue, bool constant, bool direct, bool *refused = nullptr) const;     // [class.copy]
    std::set<std::uint32_t> returnedCasts_;   // `return To(r)`'s casts returnsCopied let through: layFrame's 'P' lays their temporaries
    std::string returnCopy(const Type *obj, int what, int serial, const Type *declared, bool deref, syntax::NodeId ret);
    const char *memInitShape(syntax::NodeId init, const Type *cls) const;     // a mem-initialiser's, for the census (R5-m)
    std::string newShape(syntax::NodeId id, const Substituted &s);     // a `new`'s or `delete`'s form and type, for the census (R5-i)
    bool boundNew(syntax::NodeId id, const Substituted &s, std::map<std::uint32_t, Deleted> *deletes) const;     // made from the read's facts
    bool valuePlaced(syntax::NodeId id, const Type *u, std::map<std::uint32_t, Deleted> *deletes, bool placed = true);     // `new (p) T()`, `new T()`
    bool boundPlaced(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                     std::map<std::uint32_t, Deleted> *deletes);     // `new (p) T(v)` of a bound class
    bool boundClassNew(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                       std::map<std::uint32_t, Deleted> *deletes);     // `new T(v)` of a class the read named over its parameters
    std::string xvalueConstructor(const Type *u, const Type *xr, const Signature **chosen);     // its `T(V &&)` from an xvalue of V
    std::string placedAfter(const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                            std::map<std::uint32_t, Deleted> *deletes);     // those held for their argument's call
    const Type *addressUnder(syntax::NodeId id, const Substituted &s) const;     // a placement `new`'s address under the binding
    bool boundDelete(syntax::NodeId id, const Substituted &s, std::map<std::uint32_t, Deleted> *deletes);     // `delete p` of a class
    bool heldDelete(syntax::NodeId id, const Substituted &s, std::map<std::uint32_t, Deleted> *deletes);     // `delete at.n_`, its object held
    std::string castShape(syntax::NodeId id, const Substituted &s) const;     // a cast's form and target, for the census (R5-h)
    std::string boundDestructor(syntax::NodeId member, const Type *d, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                                std::map<std::uint32_t, const Type *> *members);     // why `p[i].~T()` of a class with one replays
    std::string boundMemberCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                std::size_t *chosen, const Type **full);     // why `o.f(x)` replays, or empty
    bool templatesUndeduced(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, const Type *owner,
                            const std::string &name);
    std::string memberCallOn(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                             const Type *obj, const std::string &name, std::size_t *chosen, const Type **full, bool copies = false);     // boundMemberCall's ranking
    std::string functorCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                            std::size_t *chosen, const Type **full);     // why `m(x)` of a bound class object replays, or empty
    const Type *functorObject(syntax::NodeId callee, const Substituted &s) const;
    bool functorCallee(syntax::NodeId callee, const Substituted &s) const;     // a data member or local of a class under the binding
    const Type *resultClass(syntax::NodeId member, syntax::NodeId inner, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                            const std::map<std::uint32_t, const Type *> &members, bool *temporary, bool through = true) const;     // `f().m`'s class (R5-c step 25)
    std::string implicitMemberCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                   std::size_t *chosen, const Type **full, syntax::NodeId use = syntax::NodeId());     // why `f(x)` on `this` replays (R5-c)
    bool foundMembers(syntax::NodeId callee) const;     // the definition's lookup found members alone ([temp.dep.candidate])
    bool overScopedCall(syntax::NodeId call) const;     // an argument is a scoped call, asked after the walk
    std::string dependentMemberCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                    std::size_t *chosen, const Type **full);     // why such a `f(t)` replays, or empty (R5-c step 12)
    int bodyThis_ = -1;     // the made member body's `this`: 1 const, 0 not, -1 no member body (R5-c step 12)
    bool bodyConstructs_ = false;     // and whether it is a constructor, which builds an array member in slots the read has none for
    const Type *bodyOwner_ = nullptr;     // an ordinary class whose member template's body is made (madeMemberTemplate)
    const Type *bodyNested_ = nullptr;     // the made nested class whose member's body memberShape makes (cx-m86z)
    std::string bodyFriend_;     // a function template's specialization whose body is made, by its symbol: S8b's friend (cx-m87bn)
    const std::vector<TemplateParam> *ownParams_ = nullptr;     // its own parameters, for memberShape's values (cx-m86r)
    std::string valueCast(syntax::NodeId id, const Substituted &s,
                          const std::map<std::uint32_t, std::size_t> *calls = nullptr);     // why a cast to no reference replays, or empty
    std::vector<std::uint32_t> *castsHeld_ = nullptr;     // R5-h step 30: `(T *)f(n)` held until f is chosen (R5-e: `T(f(n))` too)
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > *arrowsHeld_ = nullptr;     // the function door's Bound::arrows
    std::map<std::uint32_t, std::pair<long long, const Type *> > *enumeratorsHeld_ = nullptr;     // and its Bound::enumerators
    std::map<std::uint32_t, Type::StaticMember> *staticsHeld_ = nullptr;     // cx-m87ar: and its Bound::statics, for `T::s`
    struct ThroughThis { const Type *type = nullptr, *owner = nullptr; int offset = 0; };     // cx-m87av: `B<T>::m` through `this`
    bool memberThrough(const Type *cls, const std::string &name, const Type *mine, ThroughThis *out) const;
    std::map<std::uint32_t, ThroughThis> *throughHeld_ = nullptr;     // the member door's Bound::through
    std::map<std::uint32_t, const Type *> *plainsHeld_ = nullptr;     // and its Bound::plains
    Copies *initsHeld_ = nullptr;     // and its Bound::inits
    static bool itself(const std::pair<std::size_t, const Type *> &i) { return i.first == static_cast<std::size_t>(-1); }     // no constructor: elided
    bool plainTemporaryClass(const Type *cls) const;     // `C()` its zeroed bytes, the parser's plain temporary
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > *convertsHeld_ = nullptr;     // m8r5k29: the function door's Bound::converts
    std::unordered_map<std::uint32_t, const Type *> operandTypes_;     // `s[j].label == t`: an operand typed after the walk
    std::unordered_map<std::uint32_t, bool> assignedResults_;     // `c = a + b`: the operator whose class result its assignment takes
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > *returnsConverted_ = nullptr;     // m8r5e82: either door's, a return's constructor
    std::string classCast(const Type *v, const Type *to, syntax::NodeId operand);     // `(bool)a` by a's conversion function
    std::string notConverted(syntax::NodeId id, const Substituted &s);     // m8r5k37: `!a` the same way
    std::string castsAfter(const Substituted &s, std::map<std::uint32_t, std::size_t> *calls, std::map<std::uint32_t, const Type *> *members,
                           const std::vector<std::uint32_t> &held);     // those asked again over the chosen calls
    std::string resultMemberCall(syntax::NodeId call, syntax::NodeId inner, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                                 std::map<std::uint32_t, const Type *> *members);
    bool heldUnchosen(syntax::NodeId call, const std::string &why);     // a dependent-name call held for castsAfter (m8r5e12)
    struct Passed { std::uint32_t call, index; const Type *member; bool constObject; static const std::uint32_t ByThis = 0xffffffffu; };
    std::vector<Passed> *passedHeld_ = nullptr;     // `std::swap(h_, o.h_)`: a class member passed to a call its requests choose
    std::string passedFits(const std::map<std::uint32_t, std::size_t> &calls, const Passed &p) const;
    std::string passedAfter(const std::map<std::uint32_t, std::size_t> &calls, const std::vector<Passed> &held) const;
    std::string pointerCallsBind(syntax::NodeId body, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls);
    bool localEnumTaken(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, const std::map<std::uint32_t, const Type *> &members);
    std::string bindingChecked(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, const std::map<std::uint32_t, const Type *> &members);
    const Type *armUnder(syntax::NodeId arm, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                         const std::map<std::uint32_t, const Type *> &members, bool *lvalue);     // a `?:` arm's type (R5-g)
    std::string conditionalShape(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                 const std::map<std::uint32_t, const Type *> &members, std::string *shape);     // why `?:` replays (R5-g)
    std::string pointerCast(const Type *v, const Type *to, bool stat, bool again) const;     // why a cast to the pointer `to` from `v` replays (R5-h)
    int downcastBy(const Type *v, const Type *to, bool *viaVirtual) const;     // a static_cast's step back from a base (R5-h), or -1
    std::string boundClass(const Type &t) const;       // why a class bound to a type parameter replays, or empty: a class
    bool boundObject(syntax::NodeId id, const Substituted &s, bool classBound);     // an lvalue of a bound class, by its name or a pointer's
    bool classDeref(syntax::NodeId id, const Substituted &s);
    const Type *localSubscriptObject(syntax::NodeId id) const;
    bool scalarElement(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls);
    const Type *classElement(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls);
    const Type *arrayUnder(syntax::NodeId id, const Substituted &s, bool *constant);     // `m_[i]`, `o.m_`: an lvalue of array type
    bool ellipsisTakes(const Signature &f, const std::vector<const Type *> &argTypes) const;     // `printf("%d", v)`'s
    const Type *pointedThrough(syntax::NodeId id, const Substituted &s) const;     // `*e` or `e[i]`, e a name or one itself
    const Type *scalarLocal(syntax::NodeId id, const Substituted &s);
    const Type *pointedClass(syntax::NodeId id, const Substituted &s);
    const Type *arrayLocal(syntax::NodeId id, const Substituted &s);     // a scalar local by name (operatorOperands)
    bool overRead(const Type *read) const;     // a read type over the parameters: a class it names comes from the binding
    // Slice 2f: each value-dependent name of a read worth its value under `values`, by node; why it is not, or empty.
    // `types`: a parameter's value of a declared type other than int, that type ([temp.param]/5) - the read's own, or its `T`.
    std::string valueShape(syntax::NodeId body, const Specialization &sp, std::map<std::uint32_t, std::size_t> *values,
                           std::map<std::uint32_t, const Type *> *types = nullptr,
                           const std::map<std::uint32_t, std::size_t> &counted = std::map<std::uint32_t, std::size_t>(),
                           const std::string &key = std::string(), const std::string &of = std::string(),
                           const std::string &from = std::string(),     // key, of, from: enumeratorsUnder's; inits: readInits_'s, each to fold
                           const std::vector<std::uint32_t> &inits = std::vector<std::uint32_t>()) const;
    std::map<std::size_t, std::vector<std::uint32_t> > readInits_;     // cx-m87s: by `at`, Parser::blockInits_ of its read
    std::map<std::size_t, std::vector<const Type *> > readBounds_;     // cx-m87u: by `at`, Parser::blockBounds_ of its read
    std::map<std::size_t, std::vector<EnumFit> > readFits_;     // cx-m87am: by `at`, Parser::blockFits_ of its read
    std::string boundsUnder(syntax::NodeId body, const std::vector<const Type *> &bounds, const std::vector<TemplateParam> &params,
                            const std::vector<const Type *> &binding, const Substituted &s) const;     // each a bound the binding gives; else why not
    std::string valueTyped(syntax::NodeId id, const Type *held, const Type *to, bool operand, std::map<std::uint32_t, const Type *> *types) const;
    // an array local's every bound is an expression or holds no value-dependent name; `written`: or is a literal
    bool boundsRead(syntax::NodeId var, const Local &l, bool literal = false) const;
    std::string enumeratorsUnder(syntax::NodeId body, const std::string &key, const std::string &of, const std::string &from,
                                 std::map<std::uint32_t, std::size_t> *values) const;
    const EnumConst *madeEnumerator(syntax::NodeId id, const std::string &key, const std::string &of, const std::string &from, std::string *why) const;
    std::string enumeratorsTyped(syntax::NodeId body, const std::string &key, const std::string &of, const std::string &from,
                                 std::map<std::uint32_t, const Type *> *types) const;     // a wider unnamed enumeration's names, by node
    std::string enumeratorUnder(syntax::NodeId id, const std::string &key, const std::string &of, const std::string &from, std::size_t *value) const;
    std::string valuePacksRead(const Specialization &sp, bool *expands) const;     // a function's int value packs the read carries
    std::map<std::size_t, unsigned> valueUses_;     // a function template's read, by its key: what its body did with values (valueUse_)
    const TemplateDecl *functionTemplateOf(const Specialization &sp) const;     // the declaration a specialization's body stands in
    int packInSignature(const Type *t, std::size_t pack) const;     // 0 not named, 1 in `List<Ns...>` alone, -1 where the type cannot say
    bool foldUnder(syntax::NodeId id, const std::map<std::string, int> &params, const std::map<std::string, int> &consts,
                   int depth, long long *out) const;
    std::string dependentCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                              std::size_t *chosen);                                // why it waits, or empty
    std::string adlAdds(const std::string &written, const std::vector<const Type *> &given, const std::vector<std::size_t> &found) const;
    std::string qualifiedCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                              std::size_t *chosen);                                // `ns::f(x)` over the definition's set (R5-c)
    std::string adlOnlyCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                            std::size_t *chosen, const std::vector<std::size_t> *defined = nullptr);     // `f(x)` over ADL's set (R5-c)
    std::string scopedCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                           std::size_t *chosen, const Type **full);                                   // `order::less(x)`, `KeyOf::get(x)`: a static (R5-c)
    bool fixedArguments(syntax::NodeId call, std::vector<const Type *> *argTypes) const;     // [temp.nondep]: the read's deduced parameters
    bool ordinaryRead(syntax::NodeId call) const;     // the read chose a free function that is no specialization
    std::string templateCandidates(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> *calls = nullptr);    // a function template deduced at the instantiation
    std::string explicitUnder(syntax::NodeId call, const Substituted &s, std::vector<const Type *> *written, std::vector<long long> *values);
    std::string requestCall(const Specialization sp, syntax::NodeId call, const Substituted &s,
                            const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen);
    // How a set is ranked: `nulls`, which arguments are a literal 0; converting, another class's object goes to the constructors;
    // losersBuilt, a loser a converting constructor makes viable needs no slot; ownLoser, one over its own class gets one;
    // templatesMade, a constructor template's instance is ranked as made; copies, a trivially copied class lvalue binds a by-value parameter.
    struct Ranking {
        const std::vector<bool> *nulls;
        bool converting, losersBuilt, ownLoser, templatesMade, defaults, copies, builtWinner;
        const std::vector<std::size_t> *moved;     // the arguments that are a class's xvalue, which a by-value parameter moves
        std::vector<std::size_t> *viableOut;     // where asked, every viable candidate of the ranking, the best among them
        Ranking withViable(std::vector<std::size_t> *v) const { Ranking r = *this; r.viableOut = v; return r; }
        static Ranking over(const std::vector<bool> *z) { Ranking r = Ranking(); r.nulls = z; return r; }
        Ranking withMoved(const std::vector<std::size_t> *m) const { Ranking r = *this; r.moved = m; return r; }
        Ranking withConverting() const { Ranking r = *this; r.converting = true; return r; }
        Ranking withLosersBuilt() const { Ranking r = *this; r.losersBuilt = true; return r; }
        Ranking withOwnLoser() const { Ranking r = *this; r.ownLoser = true; return r; }
        Ranking withTemplatesMade(bool made) const { Ranking r = *this; r.templatesMade = made; return r; }
        Ranking withCopies(bool c) const { Ranking r = *this; r.copies = c; return r; }
        Ranking withDefaults() const { Ranking r = *this; r.defaults = true; return r; }     // R5: a candidate past the given by its defaults
        Ranking withBuiltWinner() const { Ranking r = *this; r.builtWinner = true; return r; }     // a winner a converting constructor makes viable, its temporaries the caller's
    };
    std::string rankedBest(const std::vector<std::size_t> &set, const std::vector<const Type *> &argTypes, const std::string &what,
                           std::size_t *chosen, const Ranking &how = Ranking());     // Overload::bestViable, or why not
    bool readConstructs(const Type *plain, const RankedArgument &a);     // Parser::convertingConstructor's answer, for a scalar
    struct AskedConstructs {     // RankedArgument::constructs: a class argument's constructor templates made first, as convertingConstructor makes them
        AskedConstructs(Templates *t, const Type *given, const RankedArgument &a, bool always, bool *seen);
        bool operator()(const Type *to) const;
        Templates *t;
        const Type *given;
        TypeId type;
        bool lvalue, nullConstant, always;
        bool *seen;
    };
    bool noOneArgumentTemplate(const Type *c, bool scalar = false) const;     // true: none takes one argument (a scalar one)
    bool copiesOwnClass(std::size_t fn) const;     // a copy or move constructor of the class its parameter names
    bool noConversion(const Type *g, const Type *c) const;     // true: no user-defined conversion makes a class c of a class g
    bool noConversionFunction(const Type *g, const Type *c) const;     // no conversion function of g gives c
    int takesOwnClass(std::size_t fn, const std::vector<const Type *> &given, const Type **own = nullptr) const;     // own-class params
    const Type *ownLoserClass_ = nullptr;     // rankedBest's last: the class of the own-class loser it let stand (ownLoser)
    std::map<std::uint32_t, const Type *> ownLosers_;     // by callee: that class, whose slot the replay lays (layFrame's 'T')
    struct Needing;
    std::string requestAll(const Specialization outer, std::vector<syntax::NodeId> *requests, const Substituted &s,
                           std::map<std::uint32_t, std::size_t> *calls, Needing *needing,
                           std::map<std::uint32_t, const Type *> *members = nullptr);     // each requestCall, in the doors' order
    const std::vector<TemplateDecl> *ownMemberTemplates(syntax::NodeId call) const;
    std::string ownMemberTemplateCall(const std::vector<TemplateDecl> &set, syntax::NodeId call, const Substituted &s,
                                      const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen, const Type **full);
    // `calls` the body's records so far, null before any is asked: an argument that is a call then waits for its request.
    std::string callArgTypes(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> *calls,
                             std::vector<const Type *> *argTypes, std::uint32_t first = 1, bool temporaries = false,
                             std::vector<std::size_t> *xvalues = nullptr, bool results = false, bool scoped = false);     // `xvalues`: a class's `std::move(v)`, by its index
    const Type::StaticMember *scopedStatic(syntax::NodeId a, const Substituted &s);     // cx-m87ce: `X::plain`, X a bound class
    bool staticElements(const Type *t) const;     // cx-m87cg: an array of scalars not const
    bool ownedResult(syntax::NodeId a, const Type *t, const std::map<std::uint32_t, std::size_t> &calls) const;     // cx-m87bv: `o.substr(p, n)`'s
    std::string chosenReturn(syntax::NodeId a, const std::map<std::uint32_t, std::size_t> *calls, const Type **t);     // a passed call's
    std::string conditionalArgument(syntax::NodeId a, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                    const Type **t);     // `c ? x : y` passed (R5-d step 8)
    std::string nondependentCall(syntax::NodeId call) const;       // why a call in a read body waits for the instantiation, or empty
    std::string dependentArgumentCause(syntax::NodeId call) const;  // R5-c's census: why such a call's callee is not a dependent name
    void callsUsed(const std::string &made, syntax::NodeId body, const std::map<std::uint32_t, std::size_t> &calls);
    void madeUses(const std::string &symbol);     // what a made body marks used: its calls, addresses, conversions, arrows, assignments, deletes
    void usesApart(const std::string &symbol, const std::vector<std::pair<std::string, std::size_t> > &seen, const std::string &place,
                   const std::string &census, const std::vector<std::string> &chosen = std::vector<std::string>());     // what the replay used, the made body not
    struct Apart { std::string place, census; std::size_t used; };
    std::vector<Apart> apart_;     // each use a made body's replay noted, by the body's place and census line
    std::set<std::string> madeSymbols_, madeNamed_;     // the bodies made from the read with no replay, and what they note by name
    const std::vector<std::pair<std::string, std::size_t> > *membersSeen_ = nullptr;     // the uses replayInlineBodies noted, for memberFrame
    std::set<std::size_t> madeMarked_;     // what the made bodies mark
    std::vector<std::pair<std::string, std::size_t> > unitUses_;     // every use the unit marks, by its function
    std::vector<std::pair<std::size_t, std::size_t> > unitCascades_;     // a function marked, and a deferred use that marks
    void symbolUsed(const std::string &read, const std::string &made);     // the function of the read's symbol under the binding, marked used
    std::size_t functionOf(const std::string &read, const std::string &made) const;     // the unit's function of the read's symbol under the binding, or its count
    std::vector<std::string> readChosen(syntax::NodeId id) const;     // the functions the read chose at a non-dependent operator, arrow or conversion
    std::map<std::size_t, syntax::NodeId> readBody_;            // a function template's read body, by its `afterParams`
    std::map<std::string, const Type *> localsMade_;     // a read's local class, by instance symbol and its read tag
    const Type *shapedClosure_ = nullptr;     // while memberShape asks a lambda's call operator: the read's closure
    // A body over a type pack read again for one length of it (readArity), kept by arityKey: the pack's members
    // packMember(i, m), the function parameter pack as many parameters. `arity_` and `readShift_` hold while it reads.
    // Its positions are the template's own, moved past every token once per pack length, so no two reads share a key.
    static const std::size_t arityApart = static_cast<std::size_t>(1) << 40;
    static std::size_t arityKey(std::size_t start, std::size_t n) { return start + (n + 1) * arityApart; }
    std::size_t readArity(const TemplateDecl &decl, const Packs &packs, bool valuePack = false);
    std::set<std::string> valueArity_;     // by symbol: a value pack expanded in the body, its read readArity's (a stand-in per member)
    // R5-o: a class over a type pack whose held bodies expand it, read again for one length (a member's body read at its key)
    std::size_t classArity(const TemplateDecl &decl, bool partial, std::size_t which, const std::vector<TemplateParam> &params, const Packs &packs);
    struct CoveredPick { bool partial; std::size_t which, fnFrom, fnTo; };     // a covered class's partial and its own functions
    std::map<std::string, CoveredPick> coveredPick_;
    std::map<std::string, Substituted> arityCovered_;     // by tag: coveredFor's
    const Substituted &coveredFor(const Specialization &cls, const Substituted &s);
    std::size_t memberShift_ = 0;     // while a member body of such a class is made: its read's key past the template's own
    std::size_t readOf(const PendingBody &body) const { return body.start + memberShift_; }
    syntax::NodeId arityRead(syntax::NodeId read, syntax::NodeId replay);
    int classArityDiffers(syntax::NodeId read, syntax::NodeId replay) const;
    std::size_t readAt(const Specialization &sp) const;
    const Packs *arity_ = nullptr;
    std::size_t readShift_ = 0;
    std::set<std::size_t> arityTried_;
    std::map<std::string, int> substCensus_;                     // -check=templates under -templates=subst: covered, replayed by reason
    // M8.3: a class template's or a partial's class read at the declaration, by the token its body is read from.
    std::map<std::size_t, const Type *> readClass_;
    std::map<std::size_t, std::string> readOwn_;     // its own key, a partial's the written one (`pair<const $T0,$T1>`)
    std::set<const Type *> readPartials_;            // the read classes of partials, laid over their own parameters
    std::map<std::string, int> classCensus_;                     // the class door under -templates=subst: laid equal, apart, replayed by reason
    std::string classShape(std::size_t start, const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, Substituted *s,
                           const Substituted *early = nullptr, std::vector<const Type *> *wanted = nullptr);     // early: ids carried before the replay
    bool earlyArgs(const Substituted &s, const Type *e, const Type *read, std::string *name, std::vector<TemplateArg> *args, bool itself = false,
                   const std::vector<const Type *> *pending = nullptr, bool base = false, bool argsFirst = false) const;     // pending: ids wanted first; base: 3z
    void argsCarried(Substituted *s, const Type *e, const Type *read, const Substituted *early) const;     // an id's carried argument ids, in `s`
    bool readId(const Type *e, std::string *name, std::vector<TemplateArg> *args) const;     // its own id, or readIds_'s; earlyArgs: ids to make first
    bool namesItself(std::size_t start) const;     // an id the read names with its own class as an argument (deque's iterator)
    std::string classLaid(const Type *read, const Substituted &s, const Type *made) const;     // the read's members laid under `s`, against `made`
    // Slice 3b: the read class's member functions, specials among them, as the read declared them, with the read's tag.
    std::map<std::size_t, std::pair<std::string, std::vector<Signature> > > readMembers_;
    // cx-m86f: the class door's lookup entries, put back for an out-of-line member's read, which binds to that read's class.
    struct ReadEntries {
        std::vector<Signature> functions;
        std::vector<GlobalSym> globals;
        std::vector<TypedefName> typedefs;
        std::vector<EnumConst> enums;
        std::vector<std::pair<std::string, std::vector<std::size_t> > > fnKeys;
        std::vector<std::pair<std::string, std::size_t> > globalKeys, typedefKeys, enumKeys;
    };
    std::map<std::size_t, ReadEntries> readEntries_;
    std::map<std::size_t, std::string> readOutSymbol_;     // an out-of-line member's read: the class door's member it defines
    std::map<std::string, std::vector<const Type *> > plainBases_;     // each class template's bases that depend on no parameter, from its read
    std::map<std::size_t, std::vector<TemplateParam> > readOutParams_;    // cx-m87h: and its own names for the class's parameters, none if the class's
    void keepEntries(std::size_t key, const TableSizes &base, const std::vector<TemplateParam> &params);
    void putEntries(const ReadEntries &e);
    std::size_t outOfLineWhich(const Specialization &sp, std::size_t start, const std::string &tag, const std::string &key);
    // cx-m86p: why an out-of-line static data member's definition is not made from the class door, "" if it is.
    bool dataListed(const TemplateDecl::OutOfLine &o, const Type *t) const;
    const Type *staticUnder(const Substituted &s, const Type::StaticMember &m) const;     // its type yet to be substituted, its bound laid
    bool ownStatic(std::size_t start, const Type *t) const;
    std::string staticDataShape(const Specialization &sp, const TemplateDecl::OutOfLine &o, const std::string &tag) const;
    Substituted dataBinding(const Specialization &sp) const;     // cx-m87e: sp's binding by position, as its data definitions are read
    // cx-m87e: a value of a definition's initialiser under that binding, typed: `v` an integer's, `d` a floating one's.
    struct DataValue { long long v = 0; long double d = 0; const Type *type = nullptr; };
    // cx-m87p: what a name in a definition means: a constant, or with `named` the type it names; `type` null where it is neither.
    struct DataName { DataValue v; const Type *named = nullptr; };
    // What a definition is folded under: the binding, the class, what its names mean outside it, and each parameter a member hides.
    struct DataScope {
        Substituted s;
        const Specialization *sp = nullptr;
        const Type *owner = nullptr;
        const TemplateDecl::OutOfLine *o = nullptr;
        std::map<int, DataName> hidden;
    };
    DataScope dataScope(const Specialization &sp, const TemplateDecl::OutOfLine &o, const Type *owner) const;
    bool dataFold(const DataScope &d, const DepExpr *e, DataValue *out) const;
    bool dataSized(const DataScope &d, const Type *t, DataValue *out) const;
    bool dataMember(const Type *cls, const std::string &name, DataName *out) const;     // `cls`'s own of the name
    bool dataNamed(const DataScope &d, const std::string &name, DataName *out) const;
    std::string dataOperator(const std::string &code) const;     // `pl`'s `operator+`, where no free function overloads it; else ""
    bool dataIn(const Type *cls, const std::string &name) const;     // `cls`, or a base of it, declares the name or has it
    bool dataReached(const Type *base, const std::string &name) const;     // a derived class may name it
    bool dataFolded(const DataScope &d, const Type *t, std::vector<DataValue> *out) const;
    // cx-m87w: a class member's definition built from its written initialiser; `temporary` the class its `X(...)` names, null for none.
    bool dataBuilt(const DataScope &d, const Type *t, const Type **temporary) const;
    bool sameWritten(syntax::NodeId a, syntax::NodeId b) const;
    std::string heldDefinition(const std::string &symbol, const std::function<void()> &define);
    std::string defineData(const Type::StaticMember &sm, const std::string &tag, const TemplateDecl::OutOfLine::Build &written, const Type *temporary);
    std::string classMembers(std::size_t start, Substituted s, const Type *made, const std::string &tag, std::size_t fnFrom,
                             std::map<std::string, std::string> *symbols, std::size_t fnTo = static_cast<std::size_t>(-1)) const;     // symbols: each read member's to the replay's
    std::map<std::string, std::string> readSymbol_;     // a covered class's, which its bodies' records are typed by (Typer::record)
    const std::string &symbolUnder(const std::string &symbol, const std::string &made) const;     // readSymbol_'s for a read member's in the body `made`, else `symbol`
    // A read's static local laid down as data: its object, the name written, the block that declares it, its place among the locals.
    struct StaticRead { Global object; std::string name; int block; std::size_t at; };
    std::vector<StaticRead> readStatics_;
    int keepStatic(const Global &object, const std::string &name, int block);     // -1 where its data names another object
    std::vector<StaticRead> staticsMade(const std::string &binding) const;     // each object's `name` the read's symbol
    std::string localUnder(const std::string &binding, const std::string &symbol) const;     // staticsMade's name for it, else `symbol`
    bool overRead(const Substituted &s, const Type *t) const;     // a class the read named over its parameter, the map lacks
    void readStands(std::size_t start, const Type *made, Substituted *s) const;     // the read class, and one declared apart, for `made`
    int offsetUnder(const Substituted &s, const Type *owner, const std::string &spelled, int offset) const;     // a read member's in `s`'s class
    const Type *boundUnder(const Substituted &s, const Type *owner, const std::string &spelled, const Type *t) const;     // its array's bound there
    // Slice 2b: a covered specialization's read body and its parameters' types, by symbol; what the lowering made of each.
    struct RangeMade { std::size_t begin = 0, end = 0; const Type *beginType = nullptr, *endType = nullptr, *iter = nullptr; };     // R5: rangeEnds'
    const Type *boundMemberRange(syntax::NodeId range, const Substituted &s) const;
    std::string rangeEnds(syntax::NodeId range, const Substituted &s, RangeMade *out);
    struct Bound { syntax::NodeId read; Substituted s; const Type *self = nullptr;     // cx-m87bv: the read's nested class a body is a member of
                   std::map<std::uint32_t, std::size_t> calls, values; std::map<std::uint32_t, const Type *> members;
                   std::map<std::uint32_t, std::pair<std::string, const Type *> > assigns; bool folds = false, throws = false;
                   std::map<std::uint32_t, Deleted> deletes;     // deletes: `delete p` of a class, by its node
                   // cx-m87z: how an object of class type is initialised, by node - its constructor and class: an argument by value's
                   // temporary (a member call's, a `new`'s), a `return e;`'s copy or move (form 4); no constructor, the object itself (itself()): a `return` built in
                   // the caller's object (forms 1-3, m8r5k46) and the `var` of the local it names ([class.copy]/31).
                   Copies inits;
                   std::vector<std::size_t> shapeUses;     // what substShape itself marked used (an exception object's copy, a temporary's destructor)
                   std::map<std::uint32_t, Type::StaticMember> statics;     // m8r5e14: a static member of its own class, the made class's
                   std::map<std::uint32_t, ThroughThis> through;     // cx-m87av: a data member named through its class, by the name
                   std::map<std::uint32_t, std::pair<std::size_t, const Type *> > converts;     // m8r5k29: a cast's class operand's conversion
                   std::map<std::uint32_t, std::pair<std::size_t, const Type *> > arrows;     // `it->m`: the operand's operator->
                   std::map<std::uint32_t, std::pair<long long, const Type *> > enumerators;     // `T::e`: an enumerator of the bound class
                   std::map<std::uint32_t, std::size_t> addresses;     // `&C<T>::f`: the static member function named, by the name and its `&`
                   std::map<std::uint32_t, const Type *> plains;     // `C<T>()` of a class no constructor builds, by the call and its callee
                   std::map<std::uint32_t, Applied> applied;     // `o.*p` and its call, by node (memberPointersApplied)
                   std::map<std::uint32_t, RangeMade> ranges;     // a range-for over a dependent range, by its `for`
                   std::map<std::uint32_t, const Type *> valueTypes;     // valueShape's `types`: a value's declared type other than int
                   std::map<std::string, std::size_t> ownPacks;     // a member template's own value packs, by name: Typer::boundCount's lengths
                   std::vector<PendingBody> closures; };     // each lambda's call operator, made before the body (madeMember)
    std::string functionLocals(syntax::NodeId body, const Specialization &sp, std::size_t at, Substituted *s, Bound *made);
    std::string closuresShaped(const Specialization &cls, const Substituted &s, Bound *made);
    std::string closuresMade(const std::string &body);
    const Type *closureReturns(std::size_t start, const Type *f, const Substituted &s);
    bool staticAround(syntax::NodeId body) const;
    void scopedUnder(syntax::NodeId e, const Substituted &s, Bound *under);     // cx-m87cg: each `X::plain` of `e` (scopedStatic), and an enumerator
    std::string inPlaceReturns(syntax::NodeId body, const Substituted &s, Bound *made, std::size_t open);     // open: the body's `{`
    syntax::NodeId namedReturn(syntax::NodeId body, syntax::NodeId name, const Type *cls, const Bound &made, std::size_t open) const;
    std::size_t bodyBrace(std::size_t start) const;     // the `{` (or `;`) after a function's parameters, where nrvoNamed reads from
    std::string rangesMade(syntax::NodeId body, const Substituted &s, Bound *made);
    bool inPlaceCallee(const Bound *b, std::uint32_t callee) const;
    std::string staticUnder(const Substituted &s, const Type *owner, const std::string &symbol, bool folded, bool tls, syntax::NodeId id, Bound *made);
    static std::size_t foldedAs(long long v) { return static_cast<std::size_t>(v) + 2147483648u; }     // Bound::values' form of v
    static long long foldedOf(std::size_t held) { return static_cast<long long>(held - 2147483648u); }
    // calls: callee and call nodes; values: 2f's folds, each foldedAs's; members: a member call's function type, `this` first;
    // assigns: `a.m = b.m`'s operator= (Parser::assignCalls_'s fact), by the value's node; folds: 3R-d's, each value on its node;
    // throws: a noexcept member's deduced call that may throw - [except.spec]/9's wrap where the body lays no pads (m8r5e11)
    std::map<std::string, Bound> bound_;
    bool blockUnder(const Substituted &s, std::uint32_t init, long long past, Bound *made, int depth, long long *out,
                    const std::map<int, syntax::NodeId> *locals = nullptr);     // `locals`: the body's, for a const local's value (cx-m87am)
    bool constantWorth(syntax::NodeId e, const Substituted &s, const std::map<int, syntax::NodeId> &locals, int depth, long long *out);
    std::string casesUnder(syntax::NodeId body, std::size_t at, Bound *made);    // each `case` over the parameters, at its value under them
    bool plainLabel(syntax::NodeId label) const;
    bool staticWaits(syntax::NodeId var) const;
    bool readFolded(syntax::NodeId var) const;
    bool enumeratorsFolded(syntax::NodeId body, const Bound &made) const;
    void idsFolded(syntax::NodeId body, const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, Substituted *s);
    bool staticValued(syntax::NodeId var) const;
    bool staticInit(syntax::NodeId var) const;
    const Type *staticTyped(const Substituted &s, const Local &l) const;     // cx-m87br: a dependent one's type under `s`, null where not laid
    bool staticWorth(const Substituted &s, syntax::NodeId var, const std::map<int, syntax::NodeId> &locals, long long *out);
    std::map<std::string, Substituted> coveredClass_;      // slice 3b, step 2: a covered class's binding, by its tag
    // While the function door asks a body's shape: its binding, and each id the id step made over it at first need (R1, m8r1k).
    struct Needing { const Substituted *s; std::vector<std::pair<const Type *, const Type *> > made; };
    const Type *memberOwner(const Bound &b, const Type *owner, const std::string &spelled) const;     // `n` of a nested class's body: that class
    Needing *needing_ = nullptr;
    // Step 4: the read's held member bodies with each one's symbol, by start; a class's door reason, by tag.
    std::map<std::size_t, std::vector<std::pair<PendingBody, std::string> > > readBodies_;
    std::map<std::string, std::string> classWhy_;
    std::string classSkip(std::size_t start, const std::string &tag, const std::vector<PendingBody> &bodies, const std::string &name,
                          std::size_t typedefsFrom);     // the class skip's shape
    std::map<std::size_t, std::vector<std::pair<std::string, const Type *> > > readTypedefs_;     // step (2): by start, in order
    std::string typedefsCarried(std::size_t start, const Substituted &s, std::vector<const Type *> *wanted = nullptr);
    std::vector<std::pair<std::string, const Type *> > memberTypedefs(const std::string &owner, const std::string &injected, std::size_t from) const;
    std::map<std::size_t, std::vector<MemberRecord> > readOrder_;     // R3 3R-a: by start, each member declaration in order
    std::map<std::size_t, std::size_t> readEnd_;     // 3R-l: by start, the read class's `}` (lastReadEnd_: readClassBody's last)
    std::size_t lastReadEnd_ = 0;
    const std::vector<MemberRecord> &orderOf(std::size_t start) const;
    bool ownNested(std::size_t start, const Type *t) const;     // cx-m87k: the read's nested classes, asked, held and declared ahead
    std::string nestedWhy(std::size_t start, const Substituted &s, const Substituted &outer, const std::vector<const Type *> *wanted) const;
    bool namedOwn(std::size_t start, const Type *t) const;     // `typename Queue<T>::Node`, its own nested class
    bool friendsPlain(std::size_t start) const;     // each friend the same under every binding
    void friendsFromRead(std::size_t start, const std::string &tag);
    std::map<std::size_t, std::vector<Signature> > readFriends_;     // cx-m87bf: by start, each function its friend declarations name
    void declareAhead(std::size_t start, const std::string &tag, const Type *made);
    void enumStands(std::size_t start, const Type *made, Substituted *s) const;     // cx-mend4: the enumerations' halves, a nested class's too
    void enumsAhead(std::size_t start, const std::string &tag, const Type *made);
    std::string beyondInOrder(std::size_t start) const;     // a class body's member beyond data members and functions, by name
    bool friendDefined(std::size_t start, const std::string &symbol) const;     // cx-m87bh: a friend the read class defines in its braces
    std::size_t friendFromRead(const Signature &a, const std::string &tag, const Substituted &s);     // declared and granted under the binding
    std::string friendSymbolUnder(const Signature &a, const Substituted &s);     // its symbol there
    bool friendDefinedAt(std::size_t start, std::size_t at, const std::string &tag, const std::vector<std::string> &granted);
    std::map<std::size_t, std::map<std::size_t, Signature> > readDefined_;     // a read class's friends defined in it, each by its held body's start
    std::vector<std::size_t> enumsInOrder(std::size_t start, bool *other) const;     // the `enum [E] { ... };` staticsFromRead reads
    std::vector<std::pair<std::size_t, std::size_t> > nestedByPath(std::size_t start) const;     // slice 3v: `struct N { ... };`, read by path
    void keepNested(const std::vector<MemberRecord> &order, const std::string &readTag, std::map<std::size_t, std::vector<MemberRecord> > &logs,
                    const std::vector<std::pair<PendingBody, std::string> > &held, std::size_t functionsFrom, std::size_t typedefsFrom);     // 3R-g
    std::string classBefore(std::size_t start, const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, Substituted *s,
                            std::vector<const Type *> *wanted = nullptr);
    int laidFromRead(const Type *read, const Substituted &s, ClassLaidOut *laid) const;
    std::vector<Type::BaseSpec> basesUnder(const Type *read, const Substituted &s, BasesLaid *bases, const std::string &seed = std::string()) const;
    std::string vtableHeld(const std::vector<VSlot> &mine, const std::string &tag, const std::map<std::string, std::string> &symbols) const;
    std::string tableWhy(std::size_t start, const Type *read, const Type *base, const Substituted &s) const;
    void claimSlot(const Signature &a, const Signature &f, const std::string &readTag, const std::string &tag, std::size_t ownFrom,
                   std::vector<VSlot> *slots) const;
    static const Type *tableBase(const std::vector<Type::BaseSpec> &bases);
    std::vector<const VSlot *> virtualsNamed(const Type *base, const std::string &name) const;
    bool overParameterTypes(const Type *t) const;
    void vptrsStored(const std::string &tag, const Type *cls, const std::string &symbol);
    std::map<std::size_t, ReadHead> readHeads_;     // R3 3R-j: by start, its pack and alignas as the read took them
    std::string fromReadWhyNot(std::size_t start) const;     // step (1): what a class made from the read cannot carry yet, by name
    const Type *classFromRead(const TemplateDecl &decl, const std::string &tag, bool partial, std::size_t start,
                              const std::vector<TemplateArg> &args, const Substituted &s, std::size_t pos, std::vector<PendingBody> *bodies,
                              const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                              const Type *enclosing = nullptr);     // 3R-g: with `enclosing`, its nested class `tag` (`start` its key)
    std::size_t staticAt(std::size_t start, const std::string &n, bool *cx, std::size_t *name, std::uint32_t *init = nullptr,
                         std::size_t *initTo = nullptr) const;     // a static member's declarator
    void staticAgainst(std::uint32_t init, const Type *owner, const std::string &n, const Substituted &s, const std::vector<TemplateParam> &params,
                       const std::vector<long long> &values, const std::string &enums);     // 3R-d's census: the read's node folded
    bool measuredCall(syntax::NodeId id, const Type *owner, const Substituted &s, std::size_t *size);     // cx-m87ch
    bool staticFolded(syntax::NodeId init, const Type *owner, const Substituted &s, const std::vector<TemplateParam> &params,
                      const std::map<std::string, long long> &named, const std::string &enums, long long *out, std::size_t makeAt = 0,
                      long double *dout = nullptr, ConstObject *oout = nullptr, const Type **typed = nullptr);
    bool staticBefore(std::uint32_t init, const Type *owner, const Substituted &s, const std::vector<TemplateParam> &params,
                      const std::vector<long long> &values, const std::string &enums, long long *out, std::size_t at,
                      long double *dout = nullptr, ConstObject *oout = nullptr);     // staticsFromRead's fold; `dout` a floating one's, `oout` an object's
    mutable std::size_t staticAsked_ = 0, staticDisagree_ = 0, staticAbsent_ = 0, staticUnfolded_ = 0;
    std::size_t beforeAsked_ = 0, beforeUnfolded_ = 0;     // staticBefore's: asked, and left to the re-read
    std::size_t typedDefined_ = 0, astDefined_ = 0, typedCompared_ = 0, typedDisagree_ = 0;     // constexpr statics: typed fold or re-read
    std::set<std::string> typedStatics_;     // the symbols the typed fold defined: no replay's value to hold them against
    std::map<std::string, std::size_t> staticWhy_;     // the census's unfolded, by why
    const Type *typedefRecord(std::size_t start, const Substituted &s, const Type *scope, const Type *read, std::size_t at);     // 3R-f
    bool recordWritten_ = false;     // 3R-f: typedefRecord's substitution, where argsUnder keeps an id's written value
    std::size_t typedefAsked_ = 0;
    std::map<std::string, std::size_t> typedefWhy_;     // 3R-f's census: uncarried, by why
    bool recordCarried(std::size_t start, const Substituted &s, const Type *read, const std::vector<const Type *> *wanted) const;
    std::size_t typedefLate(std::size_t start, const Substituted &s, const std::pair<std::string, const Type *> &td) const;     // 3R-f
    bool enumFromRecord(const MemberRecord &r, const Type *owner, const Type *within, const Substituted &s,
                        const std::vector<TemplateParam> &params, const std::vector<long long> &values);     // 3R-e
    std::size_t enumAsked_ = 0;
    std::set<std::string> enumApart_;     // the made classes with an enumeration of another integer than the read's: their bodies replay
    std::map<std::string, std::size_t> enumWhy_;     // 3R-e's census: unfolded, by why
    std::string staticShape(std::size_t start, const Substituted &s) const;     // what keeps the read's static data members from the read
    void staticsFromRead(std::size_t start, const TemplateDecl &decl, const std::string &tag, const Substituted &s, Type *owner, const Type *scope,
                         const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                         std::vector<PendingBody> *bodies = nullptr);     // with bodies, nestedByPath's classes too
    std::string staticsHeld(std::size_t start, const TemplateDecl &decl, const std::string &tag, const Substituted &s, const Type *made,
                            const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, const std::vector<long long> &values);
    std::vector<const TemplateDecl *> templatesOf(const std::string &tag) const;     // a class body's member templates, in order
    void templatesFromRead(std::size_t start, const std::string &tag, const TemplateDecl &decl, const std::vector<TemplateParam> &params,
                           const std::vector<const Type *> &binding, const std::vector<long long> &values, const std::vector<TemplateArg> &args,
                           const Substituted &s);
    // R3 3R-h: a read member template under `tag` from its record, the class layer substituted and recorded; or why the read is not complete.
    const char *templateUnder(const TemplateDecl &mt, const std::string &tag, const Substituted &s, const std::vector<TemplateParam> &params,
                              const std::vector<const Type *> &binding, const std::vector<long long> &values, TemplateDecl *out,
                              std::string *shape = nullptr) const;
    static const char *templateSame(const TemplateDecl &a, const TemplateDecl &b);     // under the check: the replay's against it
    mutable std::map<std::string, int> templatesCensus_;     // member templates of made classes: from the read, or why they are read again
    std::string templatesHeld(const std::string &readTag, const Substituted &s, const std::string &tag) const;
    void membersFromRead(std::size_t start, const std::string &tag, Substituted s, const Type *made, std::vector<PendingBody> *bodies, std::size_t pos);
    void idsInside(std::size_t start, const Signature &a, std::size_t pos, Substituted *ids, Substituted *s);     // its own template under other arguments, made reading `a`
    std::string memberSymbol(const Signature &a, const std::string &name, const Substituted &s, const std::string &tag) const;
    std::string memberSymbol(const Signature &a, const std::string &name, const Signature &under, const std::string &tag) const;
    std::string memberName(const Signature &a, const std::string &readTag, const std::string &tag, const Substituted &s) const;
    std::string bodyKey(std::size_t start, const std::pair<PendingBody, std::string> &h, const std::string &tag, const Substituted &s) const;
    std::string classWhy(const std::string &tag) const;
    std::map<std::string, int> memberCensus_;
    std::map<std::string, int> conditionalCensus_;     // R5-g: each `?:` of a body substShape passed, by its shape
    std::map<std::string, int> splitCensus_;     // m8r5e54: each deduced call requestCall refuses, by what it fails and where
    std::string memberShape(Specialization cls, const PendingBody &body, const Substituted &s, Bound *made);     // a covered body: typed beside its replay
    bool classDeclares(const Type *c, const std::string &written) const;
    const Type *chosenType(const std::string &binding, std::uint32_t id) const;     // the function a bound call's node records
    std::map<std::string, int> builtCensus_;
    // Slice 2c, step 1: a read's frame steps by its `afterParams`; the frame they lay under a binding against the replay's.
    std::map<std::size_t, std::vector<FrameEvent> > readFrames_;
    std::map<std::string, int> frameCensus_;
    std::string apartAt_;     // the census's: where layFrame's last kinds-apart stood, the replay's steps from there
    const Type *frameReturns_ = nullptr;     // cx-m86g: layFrame's 'R' where the read's return type stays dependent
    const Type *instanceReturns(const std::string &symbol) const;
    bool guardLaid_ = false;  // step 31b: layFrame's last bound a 'G' - the replay's newStorage pad, so the made function has pads
    bool ownedPads_ = false;  // R5-e: layFrame's last laid a local of a dependent class the binding gives a destructor - its pads
    std::string bodyNamed(std::size_t start, const std::string &symbol) const;
    std::string placeAt(std::size_t start) const;
    std::string layFrame(const std::vector<FrameEvent> &read, const std::vector<FrameEvent> &replay, const Substituted &s, int start, int *raised, std::vector<int> *laid,
                         const Bound *b);     // b: the body's member calls, which 'M' asks
    std::vector<std::vector<const Type *> > valueInitArguments(syntax::NodeId callee, const Type *cls, const Substituted &s, const Bound *b);
    // R5: a `T()`'s constructor's defaults read once (Parser::temporaryDefaultsRead): their "$tmp" group and the temporary's slots.
    struct DefaultsRead { syntax::NodeId group; std::vector<const Type *> slots; std::string owner; };     // owner: the function current at the read
    std::map<std::size_t, DefaultsRead> defaultsRead_;
    const DefaultsRead *defaultsOf(std::size_t f, const Type *cls);
    std::string resultsTaken(syntax::NodeId body, const std::vector<syntax::NodeId> &requests, const Bound &made, const Substituted &s);
    void defaultsWithin(const DefaultsRead &d, const std::string &to);
    const Signature *defaultedDefault(const Type *cls, std::vector<const Type *> *slots = nullptr);
    bool argumentSlotRead(syntax::NodeId a) const;     // completeCall laid argument a's own slot in a read
    bool copiesRead(syntax::NodeId call) const;     // a read logged the call's copies by value (its 'I')
    const Type *paramHeld(const FrameEvent &r, const Type *t) const;     // R5 (m8r5e80): a 'd' parameter Itanium passes by address, as its reference
    bool paramAdjusted(const std::vector<FrameEvent> &steps, const Substituted &s) const;     // cx-m87cd: a parameter of type T, T an array or a function
    // Step 2: a Function's shell, from the laid `d`, `S`, `V` and `e` steps - held against the replay's function.
    std::map<std::string, int> shellCensus_;
    std::string shellApart(const Function &g, const Function &f) const;
    // Step 2's end: the function the read made at its declaration, by `afterParams`; the replay's made from it and the shell.
    std::vector<Function> readFns_;
    std::map<std::size_t, std::size_t> readFnAt_;
    std::map<std::size_t, std::string> readSelf_;     // the read function's own symbol, which its body's recursion found (cx-m87q)
    std::string bodySelf_;                            // that of the body the function door makes, or empty
    void keepRead(std::size_t at, const Function &f);
    // A read's capturing closure (Parser::lambdaExpression): its call operator's function, body and frame steps, by its first token.
    bool keepsClosures() const { return substitute_; }
    void keepClosure(std::size_t start, const Function &f, syntax::NodeId body, const std::vector<FrameEvent> &steps) {
        keepRead(start, f);
        readBody_[start] = body, readFrames_[start] = steps;
    }
    void closureDeclared(const Type *read, Type *made, std::size_t at, std::size_t pos, bool constThis, const Type *call, const Substituted &s);
    std::set<std::size_t> standInRead_;     // by `at`, cx-m87m: the read folded a stand-in into a type it keeps no node of (standInLost_)
    std::set<std::string> standInIds_;     // cx-m87at: an id's arguments, by key, that hold a value the read folded at a stand-in
    void standInId(const std::vector<TemplateArg> &args) { standInIds_.insert(specializationKey(std::string(), args)); }
    std::set<std::size_t> specRead_;     // by `at`: the read wrote `throw(T...)`, which on the hosts no Function carries
    void memberFrame(const PendingBody &body, const Substituted &s, const std::vector<FrameEvent> &replayed);     // slice 3b: frame, shell
    // A replayed body's start where the bodies replayed before it in one call had counted a call that may throw (mayThrow_).
    std::set<std::size_t> throwsBefore_;
    bool wrapInherited(const PendingBody &body) const;
    std::map<std::string, int> madeCensus_;
    std::string madeFromRead(const Specialization &sp, const Substituted &s, const std::vector<FrameEvent> &read, const std::vector<int> &laid, std::vector<Function> *out);
    bool dependentCallee(const Substituted &s, const std::string &symbol, syntax::NodeId fn) const;
    std::string madeApart(const Function &g, const Function &f) const;
    // A covered body's constants as the Typer reads them under `symbol`'s binding, against its replay's: apart fails the unit.
    void constantsHeld(const std::string &symbol, syntax::NodeId replay, std::size_t start);
    std::string constantsApart(const std::string &symbol, syntax::NodeId read, syntax::NodeId replay) const;
    long long constantOf(const Bound *b, syntax::NodeId id, bool *has) const;
    bool madeWithoutReplay(const Specialization &sp, const Substituted &s, int startAlign, int alignHad, std::string *why, const PendingBody *member = nullptr,
                           const std::vector<std::string> *guards = nullptr);
    // cx-m87bz: a class's implicit constructor, its member initialisers read as a written `C() {}`'s, by the first one's token.
    std::map<std::size_t, std::size_t> implicitRead_;       // where that read's body is kept
    std::map<std::size_t, std::string> implicitUnread_;     // and why there is none
    std::set<std::string> implicitMade_;                    // by symbol: its initialisers from the read, for the Typer
    std::map<std::string, long> implicitWhy_;               // why an implicit constructor's go back to the tokens
    bool implicitShape_ = false;                            // memberShape's, of one: its bases are Classes' to build
    std::size_t firstInit(const std::string &tag) const;
    bool scalarList(syntax::NodeId init, const Type *t) const;     // `{1, 2}` over an array of numbers that holds them
    void implicitBodies(const std::string &readTag, const std::string &name, std::vector<PendingBody> *bodies);
    void implicitKept(const PendingBody &body, std::size_t mark, const std::string &refused);
    bool implicitFromRead(std::size_t which, const Type *type);
    // cx-m87cf: each default argument of a read class's member functions, by its first token: its node, or why a call reads it again.
    std::map<std::size_t, std::pair<syntax::NodeId, std::string> > argumentRead_;
    std::map<std::size_t, std::size_t> argumentTo_;     // each one's end, by its first token
    std::string defaultPart(syntax::NodeId id, const Signature &f, const Specialization &sp, const Substituted &s, std::size_t at, std::vector<DefaultPart> *out);
    std::string defaultObject(syntax::NodeId id, const Type *type, const Signature &f, const Specialization &sp, const Substituted &s, std::size_t at,
                              std::vector<DefaultPart> *out);
    std::string defaultCall(syntax::NodeId id, const Signature &f, const Specialization &sp, const Substituted &s, std::size_t at, std::vector<DefaultPart> *out);
    void argumentsRead(const std::string &readTag, std::size_t from);
    void templateArgumentsRead(const std::string &owner, std::size_t from);
    void argumentRead(const Type *cls, const std::vector<std::size_t> &starts);
    void defaultsNoted(const std::string &symbol, std::size_t readAt);     // each temporary's defaults, for the lowering's construct
    std::map<std::size_t, std::pair<std::string, Substituted> > memberMade_;     // by start: a covered member body owed no replay, its symbol
    bool madeMember(const PendingBody &body);           // in replayInlineBodies, in place of its topLevel: false replays it
    std::string foldsHeld(const std::string &symbol, std::vector<std::string> *held = nullptr) const;     // why a fold makes a held body ahead
    bool heldBody(const std::string &symbol) const;     // a class specialization's member body still held for its batch
    struct BuiltBy { std::string symbol; const Type *signature; bool zeroed; bool defaulted; };     // zeroed: `: m()` by an implicit constructor
    typedef std::vector<std::pair<std::string, BuiltBy> > Built;     // by memberBuilt_ keys
    std::string membersBuilt(const PendingBody &body, const std::string &symbol, Built *out, std::vector<std::string> *guards,
                             const Substituted &s, std::vector<std::string> *pads = nullptr);     // what the read builds members by
    std::string basesDestroyed(const std::string &tag, const Type *cls, const std::string &symbol, Built *out);
    std::string basesBuilt(const std::string &tag, const Type *cls, const Type *read, const std::string &symbol, Built *out,
                           std::vector<std::string> *guards, const std::map<std::string, syntax::NodeId> &named, const Substituted &s,
                           const Bound *bound, std::vector<std::string> *pads = nullptr);     // and its bases and vptrs by
    bool guardOwed(const Type *built, const Type *asRead) const;     // a pad the replay lays for it and the read did not
    std::size_t guardsOwed(const PendingBody &body, const Substituted &s) const;     // every such pad of a constructor, none stopping
    std::string memberConstructor(syntax::NodeId init, const Type *mc, const Substituted &s, const Bound &b, const Signature **chosen);
    const Type *keptValue(syntax::NodeId e, const Bound &b) const;
    bool boundByReference(syntax::NodeId arg, const Bound &b) const;
    std::string constructorFor(const Type *mc, const std::vector<const Type *> &argTypes, const std::string &what, const Signature **chosen,
                               const Ranking &how = Ranking());
    const Type *classCastTarget(syntax::NodeId id, const Substituted &s, bool listed = false);     // `C(e)`: the class C names under `s`, or null; `listed`: `C(a, b)` too
    std::string classCastTemporary(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen);
    std::string prvalueConverted(const Type *cls, const Type *from, syntax::NodeId at, const std::string &what, const Signature **f);
    bool memberTypeTemporary(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                             std::size_t *chosen, std::string *why);     // R5-e: `T(args)` of the bound class's member type T
    Ranking convertingRanking(const Type *cls, const std::vector<const Type *> &argTypes, syntax::NodeId at, const std::vector<bool> &zeros);
    const Type *boundTemporary(std::size_t f) const;     // R5-e: the class function `f` constructs, or null
    std::vector<const Type *> prvaluesBound(syntax::NodeId call, std::size_t f, const Bound &b, std::uint32_t first = 1) const;     // m8r5e42: layFrame's slots past it
    bool returnsValue(syntax::NodeId a, const Bound &b) const;
    syntax::NodeId callOf(syntax::NodeId callee, const Bound &b) const;
    bool valueInitBound(syntax::NodeId a, const Type *param) const;     // m8r5e81: `V()` bound by a `const V &` or `V &&`
    const Type *memberTypeCalled(syntax::NodeId callee, const Substituted &s);     // R5-e: the member type a callee names, or null
    const Type *temporarySignature(std::size_t f) const;     // R5-e: constructor `f`'s function type, `this` first
    std::string ownedShape(syntax::NodeId var, const Type *cls, bool array, bool param) const;     // R5-e: a class local over the parameters
    bool defaultInitNothing(const Type *cls) const;     // [dcl.init]/12: `C c;` of a class whose default constructor is trivial
    std::string ownedLocal(syntax::NodeId var, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen);
    bool movedMember(syntax::NodeId init, const Type *mc, const Substituted &s) const;     // `: m(static_cast<M &&>(x))`
    std::string movedConstructor(const Type *mc, const Signature **chosen);     // the constructor that xvalue builds it by
    const Signature *constCopy(const Type *cls, const std::vector<const Type *> &argTypes) const;     // `C(c)`, c a const C lvalue
    bool templateDeduces(const std::string &key, const std::vector<const Type *> &argTypes);     // a constructor template a candidate
    std::vector<FrameEvent> guardedFrame(const std::vector<FrameEvent> &read, std::size_t guards) const;     // with the guards' slots
    std::vector<FrameEvent> indexedFrame(const std::vector<FrameEvent> &read, const PendingBody &body, const Substituted &s) const;
    bool throwsWrapped(const Bound &b, std::size_t start, bool guarded) const;     // m8r5e11: Bound::throws's wrap, after layFrame
    void vectorLoopsMade(const Bound &b);     // the array destructor loops its deletes call
    std::string builtApart(const std::string &symbol, const Built &own) const;
    std::vector<std::string> builtFailed_;      // -check=templates: a covered body whose members' constructors differ, by place
    void memberNamed(const PendingBody &body, Function *g) const;     // its display name; a constructor's or destructor's alias
    std::map<std::string, int> replayCensus_;                   // a covered body: with no replay, beside one, replayed by reason
    // The measure (M8.3): each class specialization the unit makes, once by its tag - made from the read or replayed, and why.
    std::map<std::string, std::string> specializationCensus_;
    int specializationAgain_ = 0;                               // a tag makeClass met again: counted once, and said
    std::set<std::string> unreplayed_;                          // by symbol: typed from its read, which is its root
    std::string builtReport() const;

private:
    long census_[Doors] = {};
    // A template body's syntax by its declarator's place, the nodes already held, and the tally: first, same, text, shape.
    std::map<std::uint32_t, syntax::NodeId> bodyOnce_;
    std::vector<char> bodySeen_;
    long bodyTally_[4] = {};
    long signatureTally_[2] = {};       // replays of a function template whose signature was kept, and those whose parameters agree
    std::set<std::uint32_t> bodyShapes_;
    // The declaration's own read: read, same, text, shape, never replayed; and each reason one was not read, counted.
    long declTally_[ReadDoors][5] = {};
    std::set<std::uint32_t> declShapes_;
    std::vector<std::string> declShapeTrees_;     // each shape's two trees: the read's, then the first replay's
    std::map<std::string, int> declUnread_[ReadDoors];
    long readRaised_ = 0;       // R4-a: reads whose name found nowhere was raised as the program's error
    Parser &p_;
    // An instantiation made, keyed by the template's own position and its arguments.
    std::map<std::string, std::size_t> memberTemplateMade_;
    std::map<std::string, std::size_t> memberTemplateMaking_;     // being replayed: the function count each began at
    struct Owed { std::vector<const Type *> binding; std::vector<long long> values; std::vector<TemplateArg> args; std::size_t pos; };
    std::map<std::string, std::vector<Owed> > owedBodies_;   // by the declaration's "<owner>::<name>@<declaredAt>"
    // R5 step 3: a formed member trial's specialization, declared from its substituted signature at `at`, its body owed.
    struct OwedFormed { TemplateDecl mt; Owed w; std::size_t at; std::string made; };
    std::vector<OwedFormed> owedFormed_;
    const Signature *declareFormedMember(const TemplateDecl &mt, const Owed &w, const Type *formed, bool owe = true);
    Substitution constArrays(const Substituted &s, const TemplateDecl &decl, Substitution r) const;
    Substitution signatureUnder(Substituted *s, const TemplateDecl &decl, std::size_t pos);     // the kept pattern's, a class it needs made at the use
    const Type *formedMember(const TemplateDecl &mt, const std::vector<const Type *> &binding, const std::vector<long long> &values, const Packs &packs, std::size_t pos);
public:
    std::string madeMemberTemplate(const TemplateDecl &mt, const Owed &w, std::size_t at);
    void replayOwedMembers();     // [temp.point]: the owed bodies of those chosen, at the unit's end
};

}   // namespace sema
