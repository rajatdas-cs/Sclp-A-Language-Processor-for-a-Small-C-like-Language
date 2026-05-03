#ifndef RTL_H
#define RTL_H

#include <string>
#include <vector>
#include <map>
#include <set>
#include <ostream>
#include "tac.h"
#include "symbolTable.h"

using namespace std;

struct RTLInstr {
    string opcode;
    string dest;
    string src1;
    string src2;
    string comment;
    string comment2;  // second comment line (float comparison)
    bool   isLabel = false;
    bool   isBare  = false;   // no colon, no arrow (for bare read/write)

    void print(ostream& out) const;
};

// ─── RTL Generator ───────────────────────────────────────────────────────────
//
//  Complies with Official Register Allocation Policy:
//  1. v0 is an expression result register. v1 is reserved for function results.
//  2. Allocation strictly ordered: First Operand, Result, Second Operand.
//  3. Temps marked as free immediately upon usage in the TAC statement.
//
class RTLGenerator {
public:
    RTLGenerator() = default;

    void generate(const TACGenerator& tac, SymbolTable* symtab);
    void print(ostream& out) const;
    bool hasStatements() const;

private:
    vector<RTLInstr>      instrs_;
    map<string, string>   tacRegMap_;   // TAC temp → register name
    set<string>           regsInUse_;   // Track all occupied registers
    set<string>           floatTemps_;  // TAC temps holding float values
    map<string, DataType> varTypes_;    // var name (no underscore) → type
    map<string, string>   strTable_;    // string literal → _str_N label
    int                   strCount_ = 0;
    SymbolTable* symtab_ = nullptr;

    // ── Emit helpers ──────────────────────────────────────────────────────────
    void emitLabel(const string& label);
    void emitInstr(const string& op, const string& dest,
                   const string& src1, const string& src2 = "",
                   const string& comment = "");
    void emitBare(const string& op, const string& comment = "");

    // ── Register allocation ───────────────────────────────────────────────────
    string getNewReg(bool isFloat);
    void   loadValue(const string& targetReg, const string& src, bool isFloat);

    // ── Operand classifiers ───────────────────────────────────────────────────
    static bool isVar        (const string& s);
    static bool isStemp      (const string& s);
    static bool isComputeTemp(const string& s);
    static bool isFloatLit   (const string& s);
    static bool isStrLit     (const string& s);
    static string stripVar   (const string& s) { return s.substr(0, s.size()-1); }

    bool isFloatVar     (const string& varWithUnderscore) const;
    bool isStringVar    (const string& varWithUnderscore) const;
    bool isFloatOperand (const string& s) const;

    // String constant label
    string getStrLabel(const string& literal);

    void processTAC(const TACInstr& instr);
};

#endif // RTL_H