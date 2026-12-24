#pragma once

#include "backend/Backend.h"
#include "ir/Ir.h"

#include <atomic>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace sema { struct HealthFinding; struct HealthFunction; struct HealthClass; }

class Driver {
public:
    // After run() returned 0: whether to say so - a compile was begun and -nologo was not given.
    bool saysDone() const { return saysDone_; }
    // What this run made, for the line above the one that says it finished: the program, the objects or the assembly.
    std::vector<std::string> produced() const;
    // How many files were compiled without the -O asked for because they write `volatile`.
    int volatileDowngrades() const { return volatileDowngrades_.load(); }
    int run(int argc, char **argv);

private:
    struct Job {
        std::string input;
        std::string output;
        // The COFF object CoffEmitter writes in process from the text, where `output` names the .s it stands for (M4.2).
        std::string object;
        // C90 or C++11, as the input's name or -std= decided (M7).
        Dialect dialect;
    };
    // `.c` is C90 and everything else C++11, unless -std= named the language for every input.
    Dialect dialectFor(const std::string &input) const;
    bool stdNamed_ = false;
    Dialect std_ = Dialect::Cxx11;

    std::string program_;
    std::vector<Job> jobs_;
    std::vector<std::string> searchPath_;
    // Inputs that are already objects: not compiled, handed to the linker.
    std::vector<std::string> alreadyObjects_;
    const Backend *backend_ = &defaultBackend();
    bool toStdout_ = false;
    bool timing_ = false;
    bool checkTyped_ = false;
    bool checkFold_ = false;        // -check=fold: each integer constant folded from the Ast and the typed tree (M6d S6)
    bool checkTemplates_ = false;   // -check=templates: a template body's replays held against its first read (M8.1)
    bool templateSubst_ = false;  // -templates=subst: M8.1-early's stand-in, off by default (Q6)
    bool aggregates14_ = true;    // -aggregates=c++14, the default: a member initialiser leaves a class an aggregate
    bool dumpSsa_ = false, checkSsa_ = false;   // -dump=ssa and -check=ssa, M3-IR 3.10
    bool run_ = false;           // -run: the program run in the VM (M8.7)
    int runStatus_ = 0;
    // -run's units, a job's -O0 module kept with its types until every job is lowered (open question 2).
    struct RunUnit { std::unique_ptr<TypeTable> types; ir::Module module; };
    std::vector<RunUnit> runUnits_;
    bool runUnits();
    std::string dumpSsaAfter_;                  // -dump=ssa=<pass>: the IR after that pass (M3b.4)
    bool dumpSyntax_ = false;
    bool dumpTyped_ = false;    // -dump=typed: the typed tree, a node a line (R12)
    bool dumpMir_ = false;       // -dump=mir[=pass]: each function's MIR on stdout, after the pipeline or the pass (M3a.1)
    std::string dumpMirAfter_;
    int keepGoing_ = 0;          // -keep-going[=N]: report up to N errors a file, not the first alone
    bool health_ = false;        // --health: no code; cppparse's report of each input (M8.8)
    std::string healthFormat_ = "text";     // --health=html: the report's Health section as cppparse's HTML writes it
    std::size_t userDirectories_ = 0;    // searchPath_'s first entries, the -I ones; the rest are this compiler's headers
    bool assemblyOnly_ = false;
    bool preprocessOnly_ = false;
    bool debug_ = false;
    int optimize_ = 0;
    bool forSize_ = false;      // -Os: -O1, the smaller code chosen where a backend offers the choice
    bool objectOnly_ = false;
    bool coffText_ = false;      // -coff=text: every instruction through the text door, the control for M4.4's gate
    unsigned threads_ = 0;
    // **Which assembler the Windows target is written for.**
    Syntax syntax_ = Syntax::Gnu;
    bool syntaxNamed_ = false;   // -masm= was given; the clang fallback asks this
    std::string linkTo_;
    std::vector<std::string> temporaries_;
    std::vector<std::string> objects_;

    struct MacroEdit {
        std::string name;
        std::string value;
        bool undef;
    };
    std::vector<MacroEdit> macroEdits_;

    bool parseArguments(int argc, char **argv);

    // A compile under -templates=subst is a trial first: what it prints is kept until the lowering has taken every body.
    struct Trial {
        std::string err, out;                  // what the trial would have printed, to stderr and to stdout
        std::set<std::string> outsideMade;     // by symbol: the bodies made from a read that the lowering refused
        std::vector<std::string> outside;      // what the lowering said of each body it refused
        bool other = false;                    // it failed some other way
        bool settled = false;                  // the lowering took every body: printed, a trial no longer
    };
    bool compile(const Job &job);
    // --health: cppparse's checks of one unit, its findings and functions added to the project's (M8.8)
    bool health(const std::string &input, std::vector<sema::HealthFinding> &found, std::vector<sema::HealthFunction> &functions,
                std::vector<sema::HealthClass> &classes);
    bool compileOnce(const Job &job, const std::set<std::string> &replayed, bool whole, Trial *trial, const std::string &net);

    bool runJobs();
    unsigned threadCount() const;
    unsigned threadCount(std::size_t items) const;
    // Run a batch of tool invocations on that many threads, reporting the
    // first failure with the command that produced it.
    bool runCommands(const std::vector<std::string> &commands);
    bool link();
    bool assembleObjects();
    void removeTemporaries();
    std::vector<std::pair<std::string, std::string> > macrosFor(Dialect dialect = Dialect::Cxx11) const;
    void addMacroEdit(const char *text, bool undef);

    static unsigned availableCores();

    static std::string assemblyNameFor(const std::string &source);
    std::string objectNameFor(const std::string &source) const;
    static std::string temporaryName(int index);
    static std::string temporaryName(int index, const std::string &source);
    static const char *hostCompiler();
    static const char *hostAssembler(Syntax syntax);
    // The assembler for the GNU spelling of x86_64-windows, which is a
    // different program from ml64 rather than the same one with a flag.
    static const char *hostGnuAssembler();
    static const char *hostLinker();
    std::string masmAssembler() const;
    std::string windowsLinker() const;
    // **x86_64-windows in the MASM spelling is assembled in process** (M4.2), on every host; no masm.exe is run.
    bool assemblesInProcess() const;
    static std::string objectBeside(const std::string &asmPath);
    // **The tms6747 target is assembled and linked on any host**: by asm6x,
    // the project's own C6000 assembler, and by TI's lnk6x where CCS is.
    bool targetIsTi() const;
    std::string tiAssembler() const;
    std::string tiLinker() const;
    bool linkTi();
    static void usage(char *);
    // The one line every run prints, and the switch that stops it - see
    // Driver.cpp, where both are explained.
    static const char *bannerLine();
    void standardIncludeDirectories(const std::string &argv0);
    bool quiet_ = false;
    bool saysDone_ = false;  // a compile was begun, and the line saying it finished is wanted
    std::atomic<int> volatileDowngrades_{0};
    // One job, its diagnostic caught: false where it failed, its half-written output removed.
    bool compileCaught(const Job &job);
    // --compress or --no_compress, handed to asm6x for tms6747; empty is asm6x's default, compressed.
    std::string asmCompress_;
    // -rts=: empty for the choice made at the link, "ti" for TI's rts6740, else RTS6x's directory or .lib.
    std::string rtsChoice_;
    // The predefined macros, made once on the main thread: __DATE__ and __TIME__ call localtime (review P4).
    std::vector<std::pair<std::string, std::string> > macros_;
    // And the C90 set, without __cplusplus (M7).
    std::vector<std::pair<std::string, std::string> > macrosC_;
};
