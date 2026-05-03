// ─── main.cpp ────────────────────────────────────────────────────────────────
//  Compiler driver for L3/L4.
//
//  Pipeline stages
//  ───────────────
//  1. Scan      – tokenise the source
//  2. Parse     – build the AST (inside yyparse)
//  3. TypeCheck – semantic / type analysis
//  4. TAC       – three-address code generation
//  5. RTL       – register transfer language generation
//
//  Command-line flags
//  ──────────────────
//  --show-tokens  write tokens  to <file>.toks
//  --sa-scan      stop after stage 1,  no output files
//  --sa-parse     stop after stage 2,  no output files
//  --sa-ast       stop after stage 3,  no output files
//  --sa-tac       stop after stage 4,  no output files
//  --show-ast     write AST    to <file>.ast
//  --show-tac     write TAC    to <file>.tac
//  --show-rtl     write RTL    to <file>.rtl
//  --show-asm     write SPIM   to <file>.spim
// ─────────────────────────────────────────────────────────────────────────────

#include "ast.h"
#include "symbolTable.h"
#include "tac.h"
#include "rtl.h"
#include "asm.h"

#include <iostream>
#include <fstream>
#include <functional>
#include <string>
#include <cstring>
#include <cstdio>
#include <cstdlib>

using namespace std;

// ── Bison / Flex interface ───────────────────────────────────────────────────
extern FILE* yyin;
extern int   yyparse();
extern int   yylex();
extern char* yytext;
extern ProgramNode* programRoot;

// ── Flags set by scanner / parser ───────────────────────────────────────────
bool show_tokens_flag    = false;
bool illegal_char_flag   = false;
bool semantic_error_flag = false;

// ── Token-file handle ───────────────────────────────────────────────────────
FILE*  tokens_file   = nullptr;
string global_toks_file;

// ─── Error hooks ────────────────────────────────────────────────────────────

extern "C" void error_handling() {
    illegal_char_flag = true;
    cerr << "Illegal Character\n";
    exit(1);
}

extern "C" void store_token_name(const char* token_name,
                                  const char* lexeme,
                                  int         lineno) {
    if (show_tokens_flag && tokens_file) {
        fprintf(tokens_file,
                "\tToken Name: %s \tLexeme: %s \t Lineno: %d\n",
                token_name, lexeme, lineno);
    }
}

// ─── Helpers ─────────────────────────────────────────────────────────────────

static ofstream openOut(const string& path) {
    ofstream f(path);
    if (!f.is_open()) {
        cerr << "Error: cannot create output file '" << path << "'\n";
        exit(1);
    }
    return f;
}

// ─── Options ─────────────────────────────────────────────────────────────────

struct Options {
    string sourceFile;
    bool showTokens = false;
    bool saScan     = false;
    bool saParse    = false;
    bool saAst      = false;
    bool saTac      = false;   // NEW: stop after TAC
    bool showAst    = false;
    bool showTac    = false;
    bool showRtl    = false;   // NEW: write RTL file
    bool showAsm    = false;
};

static Options parseArgs(int argc, char* argv[]) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if      (arg == "--show-tokens") o.showTokens = true;
        else if (arg == "--sa-scan")     o.saScan     = true;
        else if (arg == "--sa-parse")    o.saParse    = true;
        else if (arg == "--sa-ast")      o.saAst      = true;
        else if (arg == "--sa-tac")      o.saTac      = true;
        else if (arg == "--show-ast")    o.showAst    = true;
        else if (arg == "--show-tac")    o.showTac    = true;
        else if (arg == "--show-rtl")    o.showRtl    = true;
        else if (arg == "--show-asm")    o.showAsm    = true;
        else                             o.sourceFile = arg;
    }

    if (o.sourceFile.empty()) {
        cerr << "Usage: sclp [options] <source-file>\n"
             << "  --show-tokens   write tokens to <file>.toks\n"
             << "  --sa-scan       stop after scanning\n"
             << "  --sa-parse      stop after parsing\n"
             << "  --sa-ast        stop after type checking\n"
             << "  --sa-tac        stop after TAC generation\n"
             << "  --show-ast      write AST to <file>.ast\n"
             << "  --show-tac      write TAC to <file>.tac\n"
             << "  --show-rtl      write RTL to <file>.rtl\n"
             << "  --show-asm      write SPIM to <file>.spim\n";
        exit(1);
    }
    return o;
}

// ─── Pipeline helpers ───────────────────────────────────────────────────────

static void openTokensFile(const string& sourceFile) {
    global_toks_file = sourceFile + ".toks";
    tokens_file = fopen(global_toks_file.c_str(), "w");
    if (!tokens_file) {
        cerr << "Error: cannot create '" << global_toks_file << "'\n";
        exit(1);
    }
}

static void closeTokensFile() {
    if (tokens_file) { fclose(tokens_file); tokens_file = nullptr; }
}

// ─── main ───────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {

    Options o = parseArgs(argc, argv);

    // ── Open source file ────────────────────────────────────────────────────
    yyin = fopen(o.sourceFile.c_str(), "r");
    if (!yyin) {
        cerr << "Error: cannot open '" << o.sourceFile << "'\n";
        exit(1);
    }

    // ── Activate token recording ───────────────────────────────────────────
    if (o.showTokens) {
        show_tokens_flag = true;
        openTokensFile(o.sourceFile);
    }

    // ── Stage 1: Scan ──────────────────────────────────────────────────────
    if (o.saScan) {
        while (yylex() != 0) { }
        // sa flags never write output files
        closeTokensFile();
        return 0;
    }

    // ── Stage 2: Parse ─────────────────────────────────────────────────────
    bool parseOk = (yyparse() == 0);
    closeTokensFile();

    if (o.saParse) {
        if (!parseOk) cerr << "Parse error\n";
        return parseOk ? 0 : 1;
    }

    if (!parseOk) {
        cerr << "Parse error\n";
        if (o.showAst) { openOut(o.sourceFile + ".ast"); }
        if (o.showTac) { openOut(o.sourceFile + ".tac"); }
        if (o.showRtl) { openOut(o.sourceFile + ".rtl"); }
        if (o.showAsm) { openOut(o.sourceFile + ".spim"); }
        return 1;
    }

    // ── Stage 3: Type check ────────────────────────────────────────────────
    bool typeOk = programRoot->typeCheck();

    if (o.saAst) {
        if (!typeOk || semantic_error_flag) {
            cerr << "Semantic / type error\n";
            return 1;
        }
        return 0;
    }

    if (!typeOk || semantic_error_flag) {
        cerr << "Semantic / type error\n";
        // Create empty output files — program is invalid, no content written
        if (o.showAst) { openOut(o.sourceFile + ".ast"); }
        if (o.showTac) { openOut(o.sourceFile + ".tac"); }
        if (o.showRtl) { openOut(o.sourceFile + ".rtl"); }
        if (o.showAsm) { openOut(o.sourceFile + ".spim"); }
        return 1;
    }

    // ── AST output ─────────────────────────────────────────────────────────
    if (o.showAst && !o.saAst) {
        ofstream f = openOut(o.sourceFile + ".ast");
        streambuf* saved = cout.rdbuf(f.rdbuf());
        programRoot->print();
        cout.rdbuf(saved);
    }

    // ── Stage 4: TAC generation ────────────────────────────────────────────
    TACGenerator tacGen;
    tacGen.generate(programRoot);

    if (o.showTac) {
        if (tacGen.hasStatements()) {
            ofstream f = openOut(o.sourceFile + ".tac");
            tacGen.print(f);
        } else {
            openOut(o.sourceFile + ".tac");   // empty file
        }
    }

    if (o.saTac) return 0;

    // ── Stage 5: RTL generation ────────────────────────────────────────────
    RTLGenerator rtlGen;
    rtlGen.generate(tacGen, globalSymbolTable);

    if (o.showRtl) {
        if (rtlGen.hasStatements()) {
            ofstream f = openOut(o.sourceFile + ".rtl");
            rtlGen.print(f);
        } else {
            openOut(o.sourceFile + ".rtl");
        }
    }

    if (o.showAsm) {
        AsmGenerator asmGen;
        asmGen.generate(programRoot, rtlGen);
        ofstream f = openOut(o.sourceFile + ".spim");
        asmGen.print(f);
    }

    return 0;
}
