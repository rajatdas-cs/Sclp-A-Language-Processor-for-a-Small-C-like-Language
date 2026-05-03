#ifndef RTL_H
#define RTL_H

#include <map>
#include <ostream>
#include <set>
#include <string>
#include <vector>
#include "symbolTable.h"
#include "tac.h"

using namespace std;

struct RTLInstr {
    enum Kind {
        LABEL,
        OP,
        BARE,
        CALL,
        CALL_RESULT,
        RETURN_OP
    };

    Kind kind = OP;
    string opcode;
    string dest;
    string src1;
    string src2;
    int bytes = 0;

    void print(ostream& out) const;
};

class RTLGenerator {
public:
    void generate(const TACGenerator& tac, SymbolTable* symtab);
    void print(ostream& out) const;
    bool hasStatements() const;

    const vector<RTLInstr>& instructions() const { return instrs_; }
    const map<string, string>& stringTable() const { return strTable_; }
    const map<string, DataType>& valueTypes() const { return valueTypes_; }

private:
    vector<RTLInstr> instrs_;
    map<string, string> tacRegMap_;
    set<string> regsInUse_;
    map<string, DataType> varTypes_;
    map<string, DataType> valueTypes_;
    map<string, string> strTable_;
    int strCount_ = 0;
    SymbolTable* symtab_ = nullptr;
    string currentProc_;

    static bool isVar(const string& s);
    static bool isTemp(const string& s);
    static bool isStemp(const string& s);
    static bool isFloatLit(const string& s);
    static bool isStrLit(const string& s);
    static string stripVar(const string& s) { return s.substr(0, s.size() - 1); }

    bool isFloatValue(const string& s) const;
    bool isStringValue(const string& s) const;
    string getNewReg(bool isFloat);
    string getStrLabel(const string& literal);
    void loadValue(const string& reg, const string& value, bool isFloat);

    void emitLabel(const string& text);
    void emitOp(const string& opcode, const string& dest = "", const string& src1 = "", const string& src2 = "", int bytes = 0);
    void emitBare(const string& text, int bytes = 0);
    void emitCall(const string& func);
    void emitCallResult(const string& reg, const string& func);
    void emitReturn(const string& reg = "");

    void processTAC(const TACInstr& instr);
};

#endif // RTL_H
