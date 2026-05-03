// ─── main.cpp ────────────────────────────────────────────────────────────────
//  Compiler driver.
//
//  Pipeline stages
//  ───────────────
//  1. Scan      – tokenise the source
//  2. Parse     – build the AST (happens inside yyparse)
//  3. TypeCheck – semantic / type analysis
//  4. TAC       – three-address code generation
//
//  Command-line flags
//  ──────────────────
//  --show-tokens  write tokens to <file>.toks
//  --sa-scan      stop after stage 1
//  --show-ast     write AST to <file>.ast
//  --sa-parse     stop after stage 2
//  --sa-ast       stop after stage 3
//  --show-tac     write TAC to <file>.tac
//  --sa-* flags   never write output files
// ─────────────────────────────────────────────────────────────────────────────

#include "ast.h"
#include "symbolTable.h"
#include "tac.h"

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
    bool showAst    = false;
    bool showTac    = false;
};

static Options parseArgs(int argc, char* argv[]) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if      (arg == "--show-tokens") o.showTokens = true;
        else if (arg == "--sa-scan")     o.saScan     = true;
        else if (arg == "--sa-parse")    o.saParse    = true;
        else if (arg == "--sa-ast")      o.saAst      = true;
        else if (arg == "--show-ast")    o.showAst    = true;
        else if (arg == "--show-tac")    o.showTac    = true;
        else                             o.sourceFile = arg;
    }

    if (o.sourceFile.empty()) {
        cerr << "Usage: sclp [options] <source-file>\n"
             << "  --show-tokens   write tokens to <file>.toks\n"
             << "  --sa-scan       stop after scanning\n"
             << "  --sa-parse      stop after parsing\n"
             << "  --sa-ast        stop after type checking\n"
             << "  --show-ast      write AST to <file>.ast\n"
             << "  --show-tac      write TAC to <file>.tac\n";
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
        closeTokensFile();
        return 0;
    }

    // ── Stage 2: Parse ─────────────────────────────────────────────────────
    bool parseOk = (yyparse() == 0);   // CHANGE: capture parse status instead of exiting
    closeTokensFile();

    if (o.saParse) return 0;

    // ── If parse failed ────────────────────────────────────────────────────
    if (!parseOk) {
        cerr << "Parse error\n";

        // CHANGE: still create output files
        if (o.showAst) {
            ofstream f = openOut(o.sourceFile + ".ast");
        }

        if (o.showTac) {
            ofstream f = openOut(o.sourceFile + ".tac");
        }

        return 1;
    }

    // ── Stage 3: Type check ────────────────────────────────────────────────
    bool typeOk = programRoot->typeCheck();

    if (!typeOk || semantic_error_flag) {
        cerr << "Semantic / type error\n";

        // CHANGE: still generate AST file if requested
        if (o.showAst && !o.saAst) {
            ofstream f = openOut(o.sourceFile + ".ast");

            streambuf* saved = cout.rdbuf(f.rdbuf());
            //if (programRoot) programRoot->print();   // may be partial AST
            cout.rdbuf(saved);
        }

        // CHANGE: TAC file must still exist (even if empty)
        if (o.showTac && !o.saAst) {
            ofstream f = openOut(o.sourceFile + ".tac");
        }

        return 1;
    }

    // ── AST output ─────────────────────────────────────────────────────────
    if (o.showAst && !o.saAst) {
        ofstream f = openOut(o.sourceFile + ".ast");

        streambuf* saved = cout.rdbuf(f.rdbuf());
        programRoot->print();
        cout.rdbuf(saved);
    }

    if (o.saAst) return 0;

    // ── Stage 4: TAC generation ────────────────────────────────────────────
    TACGenerator gen;
    gen.generate(programRoot);

    if (o.showTac) {
        ofstream f = openOut(o.sourceFile + ".tac");
        gen.print(f);
    }

    return 0;
}