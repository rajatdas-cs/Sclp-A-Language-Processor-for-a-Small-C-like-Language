#include "rtl.h"
#include <iomanip>

using namespace std;

static const vector<string> INT_REGS = {
    "v0", "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9",
    "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7"
};

static const vector<string> FLOAT_REGS = {
    "f2", "f4", "f6", "f8", "f10", "f12", "f14", "f16",
    "f18", "f20", "f22", "f24", "f26", "f28", "f30"
};

void RTLInstr::print(ostream& out) const {
    if (kind == LABEL) {
        out << opcode << "\n";
        return;
    }

    if (kind == BARE) {
        out << "    " << opcode << "\n";
        return;
    }

    if (kind == CALL) {
        out << "    call " << src1 << "\n";
        return;
    }

    if (kind == CALL_RESULT) {
        out << "    " << dest << " = call " << src1 << "\n";
        return;
    }

    if (kind == RETURN_OP) {
        out << "    " << left << setw(10) << "return" << src1 << "\n";
        return;
    }

    out << "    " << left << setw(opcode.find(".d") != string::npos ? 12 : 10) << (opcode + ":");
    if (!dest.empty() && !src1.empty()) {
        out << dest << " <- " << src1;
        if (!src2.empty()) out << " , " << src2;
    } else if (!dest.empty()) {
        out << dest;
    } else if (!src1.empty() && !src2.empty()) {
        out << src1 << " , " << src2;
    } else if (!src1.empty()) {
        out << src1;
    }
    out << "\n";
}

bool RTLGenerator::isVar(const string& s) {
    return !s.empty() && s.back() == '_';
}

bool RTLGenerator::isTemp(const string& s) {
    return s.size() >= 4 && s.substr(0, 4) == "temp" && !isVar(s);
}

bool RTLGenerator::isStemp(const string& s) {
    return s.size() >= 5 && s.substr(0, 5) == "stemp";
}

bool RTLGenerator::isFloatLit(const string& s) {
    if (isVar(s) || isTemp(s) || isStemp(s) || isStrLit(s)) return false;
    return s.find('.') != string::npos;
}

bool RTLGenerator::isStrLit(const string& s) {
    return !s.empty() && s.front() == '"';
}

bool RTLGenerator::isFloatValue(const string& s) const {
    if (isFloatLit(s)) return true;
    string scoped = currentProc_ + "::" + s;
    auto it = valueTypes_.find((isTemp(s) || isStemp(s) || isVar(s)) ? scoped : s);
    if (it != valueTypes_.end()) return it->second == TYPE_FLOAT;
    if (isVar(s)) {
        it = valueTypes_.find(s);
        if (it != valueTypes_.end()) return it->second == TYPE_FLOAT;
    }
    if (isVar(s)) {
        auto vt = varTypes_.find(stripVar(s));
        return vt != varTypes_.end() && vt->second == TYPE_FLOAT;
    }
    return false;
}

bool RTLGenerator::isStringValue(const string& s) const {
    if (isStrLit(s)) return true;
    string scoped = currentProc_ + "::" + s;
    auto it = valueTypes_.find((isTemp(s) || isStemp(s) || isVar(s)) ? scoped : s);
    if (it != valueTypes_.end()) return it->second == TYPE_STRING;
    if (isVar(s)) {
        it = valueTypes_.find(s);
        if (it != valueTypes_.end()) return it->second == TYPE_STRING;
    }
    if (isVar(s)) {
        auto vt = varTypes_.find(stripVar(s));
        return vt != varTypes_.end() && vt->second == TYPE_STRING;
    }
    return false;
}

string RTLGenerator::getNewReg(bool isFloat) {
    const vector<string>& pool = isFloat ? FLOAT_REGS : INT_REGS;
    for (const string& reg : pool) {
        if (!regsInUse_.count(reg)) {
            regsInUse_.insert(reg);
            return reg;
        }
    }
    return isFloat ? "f2" : "v0";
}

string RTLGenerator::getStrLabel(const string& literal) {
    auto it = strTable_.find(literal);
    if (it != strTable_.end()) return it->second;
    string label = "_str_" + to_string(strCount_++);
    strTable_[literal] = label;
    return label;
}

void RTLGenerator::loadValue(const string& reg, const string& value, bool isFloat) {
    if (isStrLit(value)) {
        emitOp("load_addr", reg, getStrLabel(value));
    } else if (isFloatLit(value)) {
        emitOp("iLoad.d", reg, value);
    } else if (isVar(value) || isStemp(value)) {
        emitOp(isFloat ? "load.d" : "load", reg, value);
    } else if (isTemp(value) && tacRegMap_.count(value)) {
        emitOp(isFloat ? "move.d" : "move", reg, tacRegMap_[value]);
    } else {
        emitOp("iLoad", reg, value);
    }
}

void RTLGenerator::emitLabel(const string& text) {
    RTLInstr instr;
    instr.kind = RTLInstr::LABEL;
    instr.opcode = text;
    instrs_.push_back(instr);
}

void RTLGenerator::emitOp(const string& opcode, const string& dest, const string& src1, const string& src2, int bytes) {
    RTLInstr instr;
    instr.kind = RTLInstr::OP;
    instr.opcode = opcode;
    instr.dest = dest;
    instr.src1 = src1;
    instr.src2 = src2;
    instr.bytes = bytes;
    instrs_.push_back(instr);
}

void RTLGenerator::emitBare(const string& text, int bytes) {
    RTLInstr instr;
    instr.kind = RTLInstr::BARE;
    instr.opcode = text;
    instr.bytes = bytes;
    instrs_.push_back(instr);
}

void RTLGenerator::emitCall(const string& func) {
    RTLInstr instr;
    instr.kind = RTLInstr::CALL;
    instr.src1 = func;
    instrs_.push_back(instr);
}

void RTLGenerator::emitCallResult(const string& reg, const string& func) {
    RTLInstr instr;
    instr.kind = RTLInstr::CALL_RESULT;
    instr.dest = reg;
    instr.src1 = func;
    instrs_.push_back(instr);
}

void RTLGenerator::emitReturn(const string& reg) {
    RTLInstr instr;
    instr.kind = RTLInstr::RETURN_OP;
    instr.src1 = reg;
    instrs_.push_back(instr);
}

void RTLGenerator::processTAC(const TACInstr& instr) {
    switch (instr.kind) {
        case TACInstr::PROC_BEGIN:
            regsInUse_.clear();
            tacRegMap_.clear();
            currentProc_ = instr.arg1;
            emitLabel("**PROCEDURE: " + instr.arg1);
            emitLabel("**BEGIN: RTL Statements");
            break;

        case TACInstr::PROC_END:
            emitLabel("**END: RTL Statements");
            regsInUse_.clear();
            tacRegMap_.clear();
            currentProc_.clear();
            break;

        case TACInstr::LABEL:
            regsInUse_.clear();
            tacRegMap_.clear();
            emitLabel(instr.arg1 + ":");
            break;

        case TACInstr::GOTO:
            emitOp("goto", "", instr.arg1);
            regsInUse_.clear();
            tacRegMap_.clear();
            break;

        case TACInstr::IF_GOTO: {
            string reg;
            bool fromTemp = isTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
            //cout << instr.arg1 << " is " << (fromTemp ? "temp in reg " + tacRegMap_[instr.arg1] : "not temp") << endl;
            if (fromTemp) {reg = tacRegMap_[instr.arg1];}
            else {
                // cout << "Idhar\n";
                reg = getNewReg(false);
                loadValue(reg, instr.arg1, false);
            }
            cout << "Here" << instr.arg2 << " is in reg " << reg << endl;
            emitOp("bgtz", "", reg, instr.arg2);
            regsInUse_.erase(reg);
            if (fromTemp) tacRegMap_.erase(instr.arg1);
            break;
        }

        case TACInstr::READ: {
            bool isFloat = isFloatValue(instr.result);
            emitOp("iLoad", "v0", isFloat ? "7" : "5");
            emitBare("read");
            if (isTemp(instr.result)) {
                string reg = getNewReg(isFloat);
                tacRegMap_[instr.result] = reg;
                emitOp(isFloat ? "move.d" : "move", reg, isFloat ? "f0" : "v0");
            } else {
                emitOp(isFloat ? "store.d" : "store", instr.result, isFloat ? "f0" : "v0");
            }
            break;
        }

        case TACInstr::WRITE: {
            const string& src = instr.arg1;
            if (isStringValue(src)) {
                emitOp("iLoad", "v0", "4");
                if (isStrLit(src)) emitOp("load_addr", "a0", getStrLabel(src));
                else emitOp("load", "a0", src);
                emitBare("write");
            } else if (isFloatValue(src)) {
                emitOp("iLoad", "v0", "3");
                if (isTemp(src) && tacRegMap_.count(src)) {
                    emitOp("move.d", "f12", tacRegMap_[src]);
                    regsInUse_.erase(tacRegMap_[src]);
                    tacRegMap_.erase(src);
                } else if (isFloatLit(src)) {
                    emitOp("iLoad.d", "f12", src);
                } else {
                    emitOp("load.d", "f12", src);
                }
                emitBare("write");
            } else {
    if (isTemp(src) && tacRegMap_.count(src)) {
        string srcReg = tacRegMap_[src];
        if (srcReg == "v0") {
            // v0 is about to be clobbered by iLoad; save it first
            string saveReg = getNewReg(false);
            emitOp("move", saveReg, srcReg);
            regsInUse_.erase(srcReg);
            tacRegMap_[src] = saveReg;
            srcReg = saveReg;
        }
        emitOp("iLoad", "v0", "1");
        emitOp("move", "a0", srcReg);
        regsInUse_.erase(srcReg);
        tacRegMap_.erase(src);
    } else if (!isVar(src) && !isStemp(src)) {
        emitOp("iLoad", "v0", "1");
        emitOp("iLoad", "a0", src);
    } else {
        emitOp("iLoad", "v0", "1");
        emitOp("load", "a0", src);
    }
    emitBare("write");
            }
            break;
        }

        case TACInstr::COPY: {
            bool isFloat = isFloatValue(instr.result) || isFloatValue(instr.arg1);
            string srcReg;
            bool srcTemp = isTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
            if (srcTemp) srcReg = tacRegMap_[instr.arg1];
            else {
                srcReg = getNewReg(isFloat);
                loadValue(srcReg, instr.arg1, isFloat);
            }

            if (isTemp(instr.result)) {
                string destReg = getNewReg(isFloat);
                tacRegMap_[instr.result] = destReg;
                emitOp(isFloat ? "move.d" : "move", destReg, srcReg);
            } else {
                if (srcReg == "v1" || srcReg == "f0") {
                    string moveReg = getNewReg(isFloat);
                    emitOp(isFloat ? "move.d" : "move", moveReg, srcReg);
                    srcReg = moveReg;
                }
                emitOp(isFloat ? "store.d" : "store", instr.result, srcReg);
            }

            regsInUse_.erase(srcReg);
            if (srcTemp) tacRegMap_.erase(instr.arg1);
            break;
        }

        case TACInstr::ADD:
        case TACInstr::SUB:
        case TACInstr::MUL:
        case TACInstr::DIV: {
            bool isFloat = isFloatValue(instr.arg1) || isFloatValue(instr.arg2);
            string op = instr.kind == TACInstr::ADD ? "add" :
                        instr.kind == TACInstr::SUB ? "sub" :
                        instr.kind == TACInstr::MUL ? "mul" : "div";

            string lhs;
            bool lhsTemp = isTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
            if (lhsTemp) lhs = tacRegMap_[instr.arg1];
            else {
                lhs = getNewReg(isFloat);
                loadValue(lhs, instr.arg1, isFloat);
            }

            string result = getNewReg(isFloat);
            if (isTemp(instr.result)) tacRegMap_[instr.result] = result;

            string rhs;
            bool rhsTemp = isTemp(instr.arg2) && tacRegMap_.count(instr.arg2);
            if (rhsTemp) rhs = tacRegMap_[instr.arg2];
            else {
                rhs = getNewReg(isFloat);
                loadValue(rhs, instr.arg2, isFloat);
            }

            emitOp(op + (isFloat ? ".d" : ""), result, lhs, rhs);

            regsInUse_.erase(lhs);
            regsInUse_.erase(rhs);
            if (lhsTemp) tacRegMap_.erase(instr.arg1);
            if (rhsTemp) tacRegMap_.erase(instr.arg2);

            if (!isTemp(instr.result)) {
                emitOp(isFloat ? "store.d" : "store", instr.result, result);
                regsInUse_.erase(result);
            }
            break;
        }

        case TACInstr::LT_OP:
        case TACInstr::LE_OP:
        case TACInstr::GT_OP:
        case TACInstr::GE_OP:
        case TACInstr::EQ_OP:
        case TACInstr::NE_OP: {
            bool isFloat = isFloatValue(instr.arg1) || isFloatValue(instr.arg2);

            string lhs;
            bool lhsTemp = isTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
            if (lhsTemp) lhs = tacRegMap_[instr.arg1];
            else {
                lhs = getNewReg(isFloat);
                loadValue(lhs, instr.arg1, isFloat);
            }

            string result;
            if (!isFloat) {
                result = getNewReg(false);
                if (isTemp(instr.result)) tacRegMap_[instr.result] = result;
            }

            string rhs;
            bool rhsTemp = isTemp(instr.arg2) && tacRegMap_.count(instr.arg2);
            if (rhsTemp) rhs = tacRegMap_[instr.arg2];
            else {
                rhs = getNewReg(isFloat);
                loadValue(rhs, instr.arg2, isFloat);
            }

            if (isFloat) {
                string scratch = getNewReg(false);
                result = getNewReg(false);
                if (isTemp(instr.result)) tacRegMap_[instr.result] = result;
                string cmp = "seq.d";
                bool invert = false;
                if (instr.kind == TACInstr::LT_OP) cmp = "slt.d";
                else if (instr.kind == TACInstr::LE_OP) cmp = "sle.d";
                else if (instr.kind == TACInstr::GT_OP) { cmp = "sle.d"; invert = true; }
                else if (instr.kind == TACInstr::GE_OP) { cmp = "slt.d"; invert = true; }
                else if (instr.kind == TACInstr::NE_OP) { cmp = "seq.d"; invert = true; }

                emitOp(cmp, "", lhs, rhs);
                emitOp("iLoad", scratch, "1");
                emitOp("move", result, "zero");
                emitOp(invert ? "movf" : "movt", result, scratch, "0");
                regsInUse_.erase(scratch);
            } else {
                string cmp = "sne";
                if (instr.kind == TACInstr::LT_OP) cmp = "slt";
                else if (instr.kind == TACInstr::LE_OP) cmp = "sle";
                else if (instr.kind == TACInstr::GT_OP) cmp = "sgt";
                else if (instr.kind == TACInstr::GE_OP) cmp = "sge";
                else if (instr.kind == TACInstr::EQ_OP) cmp = "seq";
                emitOp(cmp, result, lhs, rhs);
            }

            regsInUse_.erase(lhs);
            regsInUse_.erase(rhs);
            if (lhsTemp) tacRegMap_.erase(instr.arg1);
            if (rhsTemp) tacRegMap_.erase(instr.arg2);

            if (!isTemp(instr.result)) {
                emitOp("store", instr.result, result);
                regsInUse_.erase(result);
            }
            break;
        }

        case TACInstr::AND_OP:
        case TACInstr::OR_OP: {
            string lhs;
            bool lhsTemp = isTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
            if (lhsTemp) lhs = tacRegMap_[instr.arg1];
            else {
                lhs = getNewReg(false);
                loadValue(lhs, instr.arg1, false);
            }

            string result = getNewReg(false);
            if (isTemp(instr.result)) tacRegMap_[instr.result] = result;

            string rhs;
            bool rhsTemp = isTemp(instr.arg2) && tacRegMap_.count(instr.arg2);
            if (rhsTemp) rhs = tacRegMap_[instr.arg2];
            else {
                rhs = getNewReg(false);
                loadValue(rhs, instr.arg2, false);
            }

            emitOp(instr.kind == TACInstr::AND_OP ? "and" : "or", result, lhs, rhs);

            regsInUse_.erase(lhs);
            regsInUse_.erase(rhs);
            if (lhsTemp) tacRegMap_.erase(instr.arg1);
            if (rhsTemp) tacRegMap_.erase(instr.arg2);

            if (!isTemp(instr.result)) {
                emitOp("store", instr.result, result);
                regsInUse_.erase(result);
            }
            break;
        }

        case TACInstr::NOT_OP: {
            string src;
            bool srcTemp = isTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
            if (srcTemp) src = tacRegMap_[instr.arg1];
            else {
                src = getNewReg(false);
                loadValue(src, instr.arg1, false);
            }

            string result = getNewReg(false);
            if (isTemp(instr.result)) tacRegMap_[instr.result] = result;
            emitOp("not", result, src);

            regsInUse_.erase(src);
            if (srcTemp) tacRegMap_.erase(instr.arg1);

            if (!isTemp(instr.result)) {
                emitOp("store", instr.result, result);
                regsInUse_.erase(result);
            }
            break;
        }

        case TACInstr::NEG: {
            bool isFloat = isFloatValue(instr.arg1);
            string src;
            bool srcTemp = isTemp(instr.arg1) && tacRegMap_.count(instr.arg1);
            if (srcTemp) src = tacRegMap_[instr.arg1];
            else {
                src = getNewReg(isFloat);
                loadValue(src, instr.arg1, isFloat);
            }

            string result = getNewReg(isFloat);
            if (isTemp(instr.result)) tacRegMap_[instr.result] = result;
            emitOp(isFloat ? "uminus.d" : "uminus", result, src);

            regsInUse_.erase(src);
            if (srcTemp) tacRegMap_.erase(instr.arg1);

            if (!isTemp(instr.result)) {
                emitOp(isFloat ? "store.d" : "store", instr.result, result);
                regsInUse_.erase(result);
            }
            break;
        }

        case TACInstr::CALL: {
            for (auto it = instr.args.rbegin(); it != instr.args.rend(); ++it) {
                bool isFloat = isFloatValue(*it);
                string reg;
                bool fromTemp = isTemp(*it) && tacRegMap_.count(*it);
                if (fromTemp) reg = tacRegMap_[*it];
                else {
                    reg = getNewReg(isFloat);
                    loadValue(reg, *it, isFloat);
                }
                emitOp("push", "", reg, "", isFloat ? 8 : 4);
                regsInUse_.erase(reg);
                if (fromTemp) tacRegMap_.erase(*it);
            }

            bool hasResult = !instr.result.empty();
            bool floatResult = hasResult && isFloatValue(instr.result);
            if (hasResult) {
                string reg = floatResult ? "f0" : "v1";
                tacRegMap_[instr.result] = reg;
                emitCallResult(reg, instr.arg1);
            } else {
                emitCall(instr.arg1);
            }

            for (const string& arg : instr.args) emitBare("pop", isFloatValue(arg) ? 8 : 4);
            break;
        }

        case TACInstr::RETURN: {
            if (!instr.arg1.empty()) {
                bool isFloat = isFloatValue(instr.arg1);
                string retReg = isFloat ? "f0" : "v1";
                if (isTemp(instr.arg1) && tacRegMap_.count(instr.arg1)) {
                    emitOp(isFloat ? "move.d" : "move", retReg, tacRegMap_[instr.arg1]);
                    regsInUse_.erase(tacRegMap_[instr.arg1]);
                    tacRegMap_.erase(instr.arg1);
                } else {
                    emitOp(isFloat ? "load.d" : "load", retReg, instr.arg1);
                }
                emitReturn(retReg);
            } else {
                emitReturn();
            }
            break;
        }
    }
}

void RTLGenerator::generate(const TACGenerator& tac, SymbolTable* symtab) {
    instrs_.clear();
    tacRegMap_.clear();
    regsInUse_.clear();
    strTable_.clear();
    strCount_ = 0;
    symtab_ = symtab;
    varTypes_ = tac.varTypes();
    valueTypes_ = tac.valueTypes();

    for (const TACInstr& instr : tac.instructions()) processTAC(instr);
}

void RTLGenerator::print(ostream& out) const {
    for (const RTLInstr& instr : instrs_) {
        if (instr.kind == RTLInstr::LABEL && instr.opcode.rfind("Label", 0) == 0) out << "\n";
        instr.print(out);
    }
}

bool RTLGenerator::hasStatements() const {
    for (const RTLInstr& instr : instrs_) {
        if (instr.kind != RTLInstr::LABEL) return true;
    }
    return false;
}
