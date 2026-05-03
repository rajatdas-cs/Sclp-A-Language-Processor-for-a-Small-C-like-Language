#include "rtl.h"
#include "tac.h"
#include "symbolTable.h"
#include <ostream>
#include <sstream>
#include <iomanip>
#include <cstdlib>

using namespace std;

// Added v0 as the first allocatable register for expressions.
// v1 is strictly excluded as it is designated for function results.
// f0/f1 are also excluded for float function results.
static const vector<string> INT_REGS = {
    "v0", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9",
    "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7"
};
static const vector<string> FLOAT_REGS = {
    "f2", "f4", "f6", "f8", "f10", "f12", "f14", "f16", "f18",
    "f20", "f22", "f24", "f26", "f28", "f30"
};

// ─── RTLInstr::print ─────────────────────────────────────────────────────────

void RTLInstr::print(ostream& out) const {
    if (isLabel) { out << opcode << "\n"; return; }

    ostringstream body;

    if (isBare) {
        body << "\t" << left << setw(12) << opcode;
    } else {
        body << "\t" << left << setw(12) << (opcode + ":");
        if (!dest.empty() && !src1.empty()) {
            body << dest << " <- " << src1;
            if (!src2.empty()) body << " , " << src2;
        } else if (!dest.empty() && !src2.empty()) {
            body << dest << " , " << src2;     
        } else if (!src1.empty() && !src2.empty()) {
            body << src1 << " , " << src2;     
        } else if (!src1.empty()) {
            body << src1;                       
        }
    }

    string line = body.str();
    if (!comment.empty()) {
        if ((int)line.size() < 44) line.resize(44, ' ');
        line += ";; " + comment;
    }
    out << line << "\n";

    if (!comment2.empty()) {
        string line2(44, ' ');
        line2[0] = '\t';
        line2 += ";; " + comment2;
        out << line2 << "\n";
    }
}

// ─── Classifiers ─────────────────────────────────────────────────────────────

bool RTLGenerator::isVar        (const string& s) { return !s.empty() && s.back() == '_'; }
bool RTLGenerator::isStemp      (const string& s) { return s.size()>=5 && s.substr(0,5)=="stemp"; }
bool RTLGenerator::isComputeTemp(const string& s) { return s.size()>=4 && s.substr(0,4)=="temp"; }
bool RTLGenerator::isFloatLit   (const string& s) {
    if (isVar(s)||isComputeTemp(s)||isStemp(s)||(!s.empty()&&s.front()=='"')) return false;
    return s.find('.')!=string::npos;
}
bool RTLGenerator::isStrLit     (const string& s) { return !s.empty() && s.front()=='"'; }

bool RTLGenerator::isFloatVar(const string& v) const {
    auto it = varTypes_.find(stripVar(v));
    if (it!=varTypes_.end()) return it->second==TYPE_FLOAT;
    if (symtab_) { Symbol* sym=symtab_->lookupSymbol(stripVar(v)); return sym&&sym->type==TYPE_FLOAT; }
    return false;
}

bool RTLGenerator::isStringVar(const string& v) const {
    auto it = varTypes_.find(stripVar(v));
    if (it != varTypes_.end()) return it->second == TYPE_STRING;
    if (symtab_) {
        Symbol* sym = symtab_->lookupSymbol(stripVar(v));
        return sym && sym->type == TYPE_STRING;
    }
    return false;
}

bool RTLGenerator::isFloatOperand(const string& s) const {
    if (isFloatLit(s)) return true;
    if (isVar(s))      return isFloatVar(s);
    if (isComputeTemp(s)) return floatTemps_.count(s) > 0;
    return false;
}

// ─── Emit helpers ─────────────────────────────────────────────────────────────

void RTLGenerator::emitLabel(const string& l) {
    RTLInstr i; i.opcode=l; i.isLabel=true; i.isBare=false; instrs_.push_back(i);
}
void RTLGenerator::emitInstr(const string& op, const string& dest,
                              const string& src1, const string& src2,
                              const string& comment) {
    RTLInstr i; i.opcode=op; i.dest=dest; i.src1=src1;
    i.src2=src2; i.comment=comment; i.isLabel=false; i.isBare=false;
    instrs_.push_back(i);
}
void RTLGenerator::emitBare(const string& op, const string& comment) {
    RTLInstr i; i.opcode=op; i.comment=comment; i.isLabel=false; i.isBare=true;
    instrs_.push_back(i);
}

// ─── Register allocation ─────────────────────────────────────────────────────

string RTLGenerator::getNewReg(bool isFloat) {
    const vector<string>& regs = isFloat ? FLOAT_REGS : INT_REGS;
    for (const string& r : regs) {
        if (regsInUse_.find(r) == regsInUse_.end()) {
            regsInUse_.insert(r);
            return r;
        }
    }
    return isFloat ? "f2" : "v0"; 
}

void RTLGenerator::loadValue(const string& targetReg, const string& src, bool isFloat) {
    if (isFloatLit(src)) {
        ostringstream cs; cs << fixed << setprecision(6) << stof(src);
        emitInstr("iLoad.d", targetReg, src, "", "Loading float number "+cs.str());
    } else if (isStrLit(src)) {
        emitInstr("load_addr", targetReg, getStrLabel(src), "", "String = " + src);
    } else if (isStemp(src) || isVar(src)) {
        if (isFloat) emitInstr("load.d", targetReg, src, "", "Loading variable "+src+" into register");
        else emitInstr("load", targetReg, src, "", "Loading variable "+src+" into register");
    } else {
        emitInstr("iLoad", targetReg, src, "", "Loading integer number "+src);
    }
}

string RTLGenerator::getStrLabel(const string& literal) {
    auto it = strTable_.find(literal);
    if (it != strTable_.end()) return it->second;
    string label = "_str_" + to_string(strCount_++);
    strTable_[literal] = label;
    return label;
}

// ─── processTAC ───────────────────────────────────────────────────────────────

void RTLGenerator::processTAC(const TACInstr& instr) {
    switch (instr.kind) {

    case TACInstr::PROC_BEGIN:
        emitLabel("**PROCEDURE: " + instr.arg1);
        emitLabel("**BEGIN: RTL Statements");
        break;

    case TACInstr::PROC_END:
        emitLabel("**END: RTL Statements");
        break;

    case TACInstr::LABEL:
        //regsInUse_.clear();
        //tacRegMap_.clear();
        emitLabel(instr.arg1 + ":");
        break;

    case TACInstr::GOTO:
        emitInstr("goto", "", instr.arg1);
        //regsInUse_.clear();
        //tacRegMap_.clear();
        break;

    case TACInstr::IF_GOTO: {
        string condReg;
        bool condIsTemp = isComputeTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
        
        if (condIsTemp) condReg = tacRegMap_[instr.arg1];
        else { condReg = getNewReg(false); loadValue(condReg, instr.arg1, false); }

        emitInstr("bgtz", condReg, "", instr.arg2);

        if (condIsTemp) { regsInUse_.erase(condReg); tacRegMap_.erase(instr.arg1); }
        else regsInUse_.erase(condReg);
        break;
    }

    case TACInstr::READ: {
        bool isFloat = isVar(instr.result) && isFloatVar(instr.result);
        
        if (isFloat) {
            emitInstr("iLoad", "v0", "7", "", "Loading 7 in v0 to indicate syscall to read double value");
            emitBare("read", "This is where syscall will be made");
            if (isComputeTemp(instr.result)) {
                string destReg = getNewReg(true);
                tacRegMap_[instr.result] = destReg;
                floatTemps_.insert(instr.result);
                emitInstr("move.d", destReg, "f0", "", "Moving the read value from register f0");
            } else {
                emitInstr("store.d", instr.result, "f0", "", "Moving the read value from register f0");
            }
        } else {
            emitInstr("iLoad", "v0", "5", "", "Loading 5 in v0 to indicate syscall to read int");
            emitBare("read", "This is where syscall will be made");
            if (isComputeTemp(instr.result)) {
                string destReg = getNewReg(false);
                tacRegMap_[instr.result] = destReg;
                emitInstr("move", destReg, "v0", "", "Moving the read value from register v0");
            } else {
                emitInstr("store", instr.result, "v0", "", "Moving the read value from register v0");
            }
        }
        break;
    }

    case TACInstr::WRITE: {
        string src = instr.arg1;
        
        if (isStrLit(src) || (isVar(src) && isStringVar(src))) {
            emitInstr("iLoad", "v0", "4", "", "Loading 4 in v0 to indicate syscall to print string value");
            if (isComputeTemp(src) && tacRegMap_.count(src)) {
                emitInstr("move", "a0", tacRegMap_[src], "", "Moving the value to be printed into register a0");
                regsInUse_.erase(tacRegMap_[src]);
                tacRegMap_.erase(src);
            } else if (isStrLit(src)) {
                emitInstr("load_addr", "a0", getStrLabel(src), "", "Moving the value to be printed into register a0");
            } else {
                emitInstr("load", "a0", src, "", "Moving the value to be printed into register a0");
            }
            emitBare("write", "This is where syscall will be made");
        } 
        else if (isFloatOperand(src)) {
            emitInstr("iLoad", "v0", "3", "", "Loading 3 in v0 to indicate syscall to print double value");
            if (isComputeTemp(src) && tacRegMap_.count(src)) {
                emitInstr("move.d", "f12", tacRegMap_[src], "", "Moving the value to be printed into register f12");
                regsInUse_.erase(tacRegMap_[src]);
                tacRegMap_.erase(src);
            } else if (isFloatLit(src)) {
                ostringstream cs; cs << fixed << setprecision(6) << stof(src);
                emitInstr("iLoad.d", "f12", src, "", "Moving the value to be printed into register f12");
            } else {
                emitInstr("load.d", "f12", src, "", "Moving the value to be printed into register f12");
            }
            emitBare("write", "This is where syscall will be made");
        } 
        else {
            emitInstr("iLoad", "v0", "1", "", "Loading 1 in v0 to indicate syscall to print integter value");
            if (isComputeTemp(src) && tacRegMap_.count(src)) {
                emitInstr("move", "a0", tacRegMap_[src], "", "Moving the value to be printed into register a0");
                regsInUse_.erase(tacRegMap_[src]);
                tacRegMap_.erase(src);
            } else if (!isVar(src) && !isComputeTemp(src)) { 
                emitInstr("iLoad", "a0", src, "", "Moving the value to be printed into register a0");
            } else {
                emitInstr("load", "a0", src, "", "Moving the value to be printed into register a0");
            }
            emitBare("write", "This is where syscall will be made");
        }
        break;
    }

    case TACInstr::COPY: {
        string dest = instr.result;
        string src  = instr.arg1;
        bool isFloat = isFloatOperand(src);

        string srcReg;
        bool srcIsTemp = isComputeTemp(src) && tacRegMap_.count(src);
        if (srcIsTemp) srcReg = tacRegMap_[src];
        else { srcReg = getNewReg(isFloat); loadValue(srcReg, src, isFloat); }

        bool destIsTemp = isComputeTemp(dest);
        if (destIsTemp) {
            string destReg = getNewReg(isFloat);
            tacRegMap_[dest] = destReg;
            if (isFloat) floatTemps_.insert(dest);
            emitInstr(isFloat ? "move.d" : "move", destReg, srcReg);
        } else {
            emitInstr(isFloat ? "store.d" : "store", dest, srcReg);
        }

        if (srcIsTemp) { regsInUse_.erase(srcReg); tacRegMap_.erase(src); }
        else regsInUse_.erase(srcReg);
        
        break;
    }

    case TACInstr::ADD: case TACInstr::SUB:
    case TACInstr::MUL: case TACInstr::DIV:
    {
        bool isFloat = isFloatOperand(instr.arg1) || isFloatOperand(instr.arg2);
        static const map<TACInstr::Kind, string> opName = {
            {TACInstr::ADD,"add"}, {TACInstr::SUB,"sub"},
            {TACInstr::MUL,"mul"}, {TACInstr::DIV,"div"},
        };
        string base = opName.at(instr.kind);
        
        string reg1;
        bool op1IsTemp = isComputeTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
        if (op1IsTemp) reg1 = tacRegMap_[instr.arg1];
        else { reg1 = getNewReg(isFloat); loadValue(reg1, instr.arg1, isFloat); }

        string resultReg;
        bool resultIsTemp = isComputeTemp(instr.result);
        if (resultIsTemp) {
            resultReg = getNewReg(isFloat);
            tacRegMap_[instr.result] = resultReg;
            if (isFloat) floatTemps_.insert(instr.result);
        } else {
            resultReg = getNewReg(isFloat);
        }

        string reg2;
        bool op2IsTemp = isComputeTemp(instr.arg2) && tacRegMap_.count(instr.arg2);
        if (op2IsTemp) reg2 = tacRegMap_[instr.arg2];
        else { reg2 = getNewReg(isFloat); loadValue(reg2, instr.arg2, isFloat); }

        emitInstr(base + (isFloat ? ".d" : ""), resultReg, reg1, reg2);

        if (op1IsTemp) { regsInUse_.erase(reg1); tacRegMap_.erase(instr.arg1); }
        else regsInUse_.erase(reg1);

        if (op2IsTemp) { regsInUse_.erase(reg2); tacRegMap_.erase(instr.arg2); }
        else regsInUse_.erase(reg2);

        if (!resultIsTemp) {
            emitInstr(isFloat ? "store.d" : "store", instr.result, resultReg);
            regsInUse_.erase(resultReg);
        }
        break;
    }

    case TACInstr::LT_OP: case TACInstr::LE_OP:
    case TACInstr::GT_OP: case TACInstr::GE_OP:
    case TACInstr::EQ_OP: case TACInstr::NE_OP:
    {
        bool isFloat = isFloatOperand(instr.arg1) || isFloatOperand(instr.arg2);

        string reg1;
        bool op1IsTemp = isComputeTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
        if (op1IsTemp) reg1 = tacRegMap_[instr.arg1];
        else { reg1 = getNewReg(isFloat); loadValue(reg1, instr.arg1, isFloat); }

        // CHANGED: Allocate the integer scratch register for the float logic 
        // *before* the result register to perfectly align with SCLP allocation tracking.
        string scratchReg;
        if (isFloat) {
            scratchReg = getNewReg(false);
        }

        string resultReg;
        bool resultIsTemp = isComputeTemp(instr.result);
        if (resultIsTemp) {
            resultReg = getNewReg(false);
            tacRegMap_[instr.result] = resultReg;
        } else {
            resultReg = getNewReg(false);
        }

        string reg2;
        bool op2IsTemp = isComputeTemp(instr.arg2) && tacRegMap_.count(instr.arg2);
        if (op2IsTemp) reg2 = tacRegMap_[instr.arg2];
        else { reg2 = getNewReg(isFloat); loadValue(reg2, instr.arg2, isFloat); }

        if (isFloat) {
            static const map<TACInstr::Kind, pair<string,bool>> floatRelOp = {
                {TACInstr::GT_OP, {"sle.d", true}}, {TACInstr::GE_OP, {"slt.d", true}},
                {TACInstr::NE_OP, {"seq.d", true}}, {TACInstr::LT_OP, {"slt.d", false}},
                {TACInstr::LE_OP, {"sle.d", false}}, {TACInstr::EQ_OP, {"seq.d", false}},
            };
            const auto& floatRel = floatRelOp.at(instr.kind);

            RTLInstr ci;
            ci.opcode = floatRel.first; ci.src1 = reg1; ci.src2 = reg2;
            ci.comment = "Negating the condition and using le for gt, lt for ge, and eq";
            ci.comment2 = "because gt, ge, and neq operations are not supported by the c";
            instrs_.push_back(ci);

            emitInstr("iLoad", scratchReg, "1");
            emitInstr("move", resultReg, "zero");
            emitInstr(floatRel.second ? "movf" : "movt", resultReg, scratchReg, "0");
            regsInUse_.erase(scratchReg);

        } else {
            static const map<TACInstr::Kind, string> opName = {
                {TACInstr::LT_OP,"slt"}, {TACInstr::LE_OP,"sle"},
                {TACInstr::GT_OP,"sgt"}, {TACInstr::GE_OP,"sge"},
                {TACInstr::EQ_OP,"seq"}, {TACInstr::NE_OP,"sne"},
            };
            emitInstr(opName.at(instr.kind), resultReg, reg1, reg2);
        }

        if (op1IsTemp) { regsInUse_.erase(reg1); tacRegMap_.erase(instr.arg1); }
        else regsInUse_.erase(reg1);

        if (op2IsTemp) { regsInUse_.erase(reg2); tacRegMap_.erase(instr.arg2); }
        else regsInUse_.erase(reg2);

        if (!resultIsTemp) {
            emitInstr("store", instr.result, resultReg);
            regsInUse_.erase(resultReg);
        }
        break;
    }

    case TACInstr::AND_OP:
    case TACInstr::OR_OP: {
        string opcode = (instr.kind == TACInstr::AND_OP) ? "and" : "or";
        
        string reg1;
        bool op1IsTemp = isComputeTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
        if (op1IsTemp) reg1 = tacRegMap_[instr.arg1];
        else { reg1 = getNewReg(false); loadValue(reg1, instr.arg1, false); }

        string resultReg = getNewReg(false);
        bool resultIsTemp = isComputeTemp(instr.result);
        if (resultIsTemp) tacRegMap_[instr.result] = resultReg;

        string reg2;
        bool op2IsTemp = isComputeTemp(instr.arg2) && tacRegMap_.count(instr.arg2);
        if (op2IsTemp) reg2 = tacRegMap_[instr.arg2];
        else { reg2 = getNewReg(false); loadValue(reg2, instr.arg2, false); }

        emitInstr(opcode, resultReg, reg1, reg2);

        if (op1IsTemp) { regsInUse_.erase(reg1); tacRegMap_.erase(instr.arg1); }
        else regsInUse_.erase(reg1);

        if (op2IsTemp) { regsInUse_.erase(reg2); tacRegMap_.erase(instr.arg2); }
        else regsInUse_.erase(reg2);

        if (!resultIsTemp) {
            emitInstr("store", instr.result, resultReg);
            regsInUse_.erase(resultReg);
        }
        break;
    }

    case TACInstr::NOT_OP: {
        string reg1;
        bool op1IsTemp = isComputeTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
        if (op1IsTemp) reg1 = tacRegMap_[instr.arg1];
        else { reg1 = getNewReg(false); loadValue(reg1, instr.arg1, false); }

        string resultReg = getNewReg(false);
        bool resultIsTemp = isComputeTemp(instr.result);
        if (resultIsTemp) tacRegMap_[instr.result] = resultReg;

        emitInstr("not", resultReg, reg1);

        if (op1IsTemp) { regsInUse_.erase(reg1); tacRegMap_.erase(instr.arg1); }
        else regsInUse_.erase(reg1);

        if (!resultIsTemp) {
            emitInstr("store", instr.result, resultReg);
            regsInUse_.erase(resultReg);
        }
        break;
    }

    case TACInstr::NEG: {
        bool isFloat = isFloatOperand(instr.arg1);
        
        string reg1;
        bool op1IsTemp = isComputeTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
        if (op1IsTemp) reg1 = tacRegMap_[instr.arg1];
        else { reg1 = getNewReg(isFloat); loadValue(reg1, instr.arg1, isFloat); }

        string resultReg = getNewReg(isFloat);
        bool resultIsTemp = isComputeTemp(instr.result);
        if (resultIsTemp) {
            tacRegMap_[instr.result] = resultReg;
            if (isFloat) floatTemps_.insert(instr.result);
        }

        emitInstr(isFloat ? "uminus.d" : "uminus", resultReg, reg1);

        if (op1IsTemp) { regsInUse_.erase(reg1); tacRegMap_.erase(instr.arg1); }
        else regsInUse_.erase(reg1);

        if (!resultIsTemp) {
            emitInstr(isFloat ? "store.d" : "store", instr.result, resultReg);
            regsInUse_.erase(resultReg);
        }
        break;
    }

    } // switch
}

// ─── generate / print / hasStatements ────────────────────────────────────────

void RTLGenerator::generate(const TACGenerator& tac, SymbolTable* symtab) {
    symtab_   = symtab;
    varTypes_ = tac.varTypes();
    for (const TACInstr& instr : tac.instructions())
        processTAC(instr);
}

void RTLGenerator::print(ostream& out) const {
    int headersDone = 0;
    for (const RTLInstr& instr : instrs_) {
        if (instr.isLabel) {
            if (headersDone < 2) {
                out << instr.opcode << "\n";
                headersDone++;
            } else if (instr.opcode.substr(0,5) == "**END") {
                out << instr.opcode << "\n";
            } else {
                out << "\n" << instr.opcode << "\n";
            }
        } else {
            instr.print(out);
        }
    }
}

bool RTLGenerator::hasStatements() const {
    for (const auto& i : instrs_)
        if (!i.isLabel) return true;
    return false;
}
