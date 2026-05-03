#include "asm.h"
#include "symbolTable.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

using namespace std;

static int stempNumber(const string& name) {
    return atoi(name.c_str() + 5);
}

static int strLabelNumber(const string& label) {
    size_t pos = label.rfind('_');
    return pos == string::npos ? 0 : atoi(label.c_str() + pos + 1);
}

bool AsmGenerator::isFloatReg(const string& reg) {
    return !reg.empty() && reg[0] == 'f';
}

bool AsmGenerator::isHeaderLabel(const string& label) {
    return label.size() >= 2 && label[0] == '*' && label[1] == '*';
}

bool AsmGenerator::isStemp(const string& name) {
    return name.size() >= 5 && name.substr(0, 5) == "stemp";
}

string AsmGenerator::resolveLocation(const string& proc, const string& operand) const {
    auto fit = frames_.find(proc);
    if (fit != frames_.end()) {
        auto sit = fit->second.slots.find(operand);
        if (sit != fit->second.slots.end()) return sit->second;
    }
    return operand;
}

void AsmGenerator::buildLayouts(ProgramNode* program, const RTLGenerator& rtl) {
    globals_.clear();
    frames_.clear();

    for (const auto& gv : program->globalVariables) {
        GlobalEntry e;
        e.name    = gv.name + "_";
        e.type    = gv.isArray ? TYPE_INT : gv.type;
        e.isArray = gv.isArray;
        e.byteSize = gv.isArray
            ? dataTypeSize(gv.elemType) * gv.totalElements()
            : dataTypeSize(gv.type);
        globals_.push_back(e);
    }

    map<string, vector<string>> procStemps;
    string currentProc;
    for (const RTLInstr& instr : rtl.instructions()) {
        if (instr.kind == RTLInstr::LABEL && instr.opcode.rfind("**PROCEDURE: ", 0) == 0) {
            currentProc = instr.opcode.substr(13);
            continue;
        }
        if (currentProc.empty() || instr.kind == RTLInstr::LABEL) continue;

        const string values[] = {instr.dest, instr.src1, instr.src2};
        for (const string& value : values) {
            if (!isStemp(value)) continue;
            auto& bucket = procStemps[currentProc];
            if (find(bucket.begin(), bucket.end(), value) == bucket.end()) bucket.push_back(value);
        }
    }

    for (ProcedureNode* proc : program->procedures) {
        string label = procedureLabel(proc->name);
        FrameLayout frame;
        int offset = 0;

        auto stemps = procStemps[label];
        sort(stemps.begin(), stemps.end(), [](const string& a, const string& b) {
            return stempNumber(a) < stempNumber(b);
        });

        auto allocSlot = [&](const string& name) {
            auto it = rtl.valueTypes().find(label + "::" + name);
            DataType type = it == rtl.valueTypes().end() ? TYPE_INT : it->second;
            offset -= dataTypeSize(type);
            frame.slots[name] = to_string(offset) + "($fp)";
        };

        bool hasReturnSlot = !stemps.empty() && stemps.front() == "stemp0" && proc->returnType != TYPE_VOID;
        if (hasReturnSlot) allocSlot("stemp0");

        for (const auto& local : proc->localVariables) {
            int sz = local.isArray
                ? dataTypeSize(local.elemType) * local.totalElements()
                : dataTypeSize(local.type);
            offset -= sz;
            frame.slots[local.name + "_"] = to_string(offset) + "($fp)";
        }

        for (const string& stemp : stemps) {
            if (hasReturnSlot && stemp == "stemp0") continue;
            allocSlot(stemp);
        }

        int paramOffset = 8;
        for (const auto& param : proc->parameters) {
            frame.slots[param.name + "_"] = to_string(paramOffset) + "($fp)";
            paramOffset += dataTypeSize(param.type);
        }

        frame.frameSize = 8 - offset;
        frames_[label] = frame;
    }
}

void AsmGenerator::emitDataSection(const RTLGenerator& rtl) {
    if (globals_.empty() && rtl.stringTable().empty()) return;

    lines_.push_back(".data");
    for (const auto& global : globals_) {
        if (global.isArray) {
            lines_.push_back(global.name + ": .space " + to_string(global.byteSize));
        } else {
            lines_.push_back(global.name + ": " + (global.type == TYPE_FLOAT ? ".double 0.0" : ".word 0"));
        }
    }
    vector<pair<string, string>> strings;
    for (const auto& str : rtl.stringTable()) {
        strings.push_back({str.second, str.first});
    }
    sort(strings.begin(), strings.end(), [](const pair<string, string>& a, const pair<string, string>& b) {
        return strLabelNumber(a.first) < strLabelNumber(b.first);
    });
    for (const auto& str : strings) {
        lines_.push_back(str.first + ": .asciiz " + str.second);
    }
    lines_.push_back("");
}

void AsmGenerator::emitProcedure(const string& procLabel, const vector<RTLInstr>& body) {
    FrameLayout frame = frames_[procLabel];
    string epilogue = "epilogue_" + procLabel;

    lines_.push_back(".text");
    lines_.push_back(".globl " + procLabel);
    lines_.push_back(procLabel + ":");
    lines_.push_back("    sw $ra, 0($sp)");
    lines_.push_back("    sw $fp, -4($sp)");
    lines_.push_back("    sub $fp, $sp, 4");
    lines_.push_back("    sub $sp, $sp, " + to_string(frame.frameSize));
    lines_.push_back("");

    for (const RTLInstr& instr : body) {
        if (instr.kind == RTLInstr::LABEL) {
            if (!isHeaderLabel(instr.opcode)) lines_.push_back(instr.opcode);
            continue;
        }

        if (instr.kind == RTLInstr::BARE) {
            if (instr.opcode == "pop") {
                lines_.push_back("    add $sp, $sp, " + to_string(instr.bytes));
            } else {
                lines_.push_back("    syscall");
            }
            continue;
        }

        if (instr.kind == RTLInstr::CALL || instr.kind == RTLInstr::CALL_RESULT) {
            lines_.push_back("    jal " + instr.src1);
            continue;
        }

        if (instr.kind == RTLInstr::RETURN_OP) {
            lines_.push_back("    j " + epilogue);
            continue;
        }

        const string& op = instr.opcode;
        if (op == "iLoad") {
            lines_.push_back("    li $" + instr.dest + ", " + instr.src1);
        } else if (op == "iLoad.d") {
            lines_.push_back("    li.d $" + instr.dest + ", " + instr.src1);
        } else if (op == "load") {
            lines_.push_back("    lw $" + instr.dest + ", " + resolveLocation(procLabel, instr.src1));
        } else if (op == "load.d") {
            lines_.push_back("    l.d $" + instr.dest + ", " + resolveLocation(procLabel, instr.src1));
        } else if (op == "store") {
            lines_.push_back("    sw $" + instr.src1 + ", " + resolveLocation(procLabel, instr.dest));
        } else if (op == "store.d") {
            lines_.push_back("    s.d $" + instr.src1 + ", " + resolveLocation(procLabel, instr.dest));
        } else if (op == "move") {
            lines_.push_back("    move $" + instr.dest + ", $" + instr.src1);
        } else if (op == "move.d") {
            lines_.push_back("    mov.d $" + instr.dest + ", $" + instr.src1);
        } else if (op == "load_addr") {
            string loc = resolveLocation(procLabel, instr.src1);
            // If it resolved to an offset($fp) form it's a local; use addiu
            if (loc.find("($fp)") != string::npos) {
                string offsetPart = loc.substr(0, loc.find('('));
                lines_.push_back("    addiu $" + instr.dest + ", $fp, " + offsetPart);
            } else {
                lines_.push_back("    la $" + instr.dest + ", " + loc);
            }
        } else if (op == "goto") {
            lines_.push_back("    j " + instr.src1);
        } else if (op == "bgtz") {
            lines_.push_back("    bgtz $" + instr.src1 + ", " + instr.src2);
        } else if (op == "uminus.d") {
            lines_.push_back("    neg.d $" + instr.dest + ", $" + instr.src1);
        } else if (op == "slt.d") {
            lines_.push_back("    c.lt.d $" + instr.src1 + ", $" + instr.src2);
        } else if (op == "sle.d") {
            lines_.push_back("    c.le.d $" + instr.src1 + ", $" + instr.src2);
        } else if (op == "seq.d") {
            lines_.push_back("    c.eq.d $" + instr.src1 + ", $" + instr.src2);
        } else if (op == "push") {
            if (isFloatReg(instr.src1)) {
                lines_.push_back("    s.d $" + instr.src1 + ", -4($sp)");
                lines_.push_back("    sub $sp, $sp, 8");
            } else {
                lines_.push_back("    sw $" + instr.src1 + ", 0($sp)");
                lines_.push_back("    sub $sp, $sp, 4");
            }
        } else if (op == "load_ind") {
            // lw dest, 0(src1)
            lines_.push_back("    lw $" + instr.dest + ", 0($" + instr.src1 + ")");
        } else if (op == "load_ind.d") {
            lines_.push_back("    l.d $" + instr.dest + ", 0($" + instr.src1 + ")");
        } else if (op == "store_ind") {
            // sw src1, 0(dest)
            lines_.push_back("    sw $" + instr.src1 + ", 0($" + instr.dest + ")");
        } else if (op == "store_ind.d") {
            lines_.push_back("    s.d $" + instr.src1 + ", 0($" + instr.dest + ")");
        } else if (op == "not") {
            lines_.push_back("    xori $" + instr.dest + ", $" + instr.src1 + ", 1");
        } else if (instr.dest.empty()) {
            lines_.push_back("    " + op + " $" + instr.src1 + ", $" + instr.src2);
        } else if (instr.src2.empty()) {
            lines_.push_back("    " + op + " $" + instr.dest + ", $" + instr.src1);
        } else {
            string rhs2 = instr.src2;
            if (!rhs2.empty() && rhs2[0] != '$' && !isdigit(rhs2[0]) && rhs2[0] != '-') rhs2 = "$" + rhs2;
            if (!instr.src2.empty() && (isdigit(instr.src2[0]) || instr.src2[0] == '-')) rhs2 = instr.src2;
            lines_.push_back("    " + op + " $" + instr.dest + ", $" + instr.src1 + ", " + rhs2);
        }
    }

    lines_.push_back(epilogue + ":");
    lines_.push_back("    add $sp, $sp, " + to_string(frame.frameSize));
    lines_.push_back("    lw $fp, -4($sp)");
    lines_.push_back("    lw $ra, 0($sp)");
    lines_.push_back("    jr $ra");
}

void AsmGenerator::generate(ProgramNode* program, const RTLGenerator& rtl) {
    lines_.clear();
    buildLayouts(program, rtl);
    emitDataSection(rtl);

    map<string, vector<RTLInstr>> procBodies;
    string currentProc;
    for (const RTLInstr& instr : rtl.instructions()) {
        if (instr.kind == RTLInstr::LABEL && instr.opcode.rfind("**PROCEDURE: ", 0) == 0) {
            currentProc = instr.opcode.substr(13);
            continue;
        }
        if (!currentProc.empty()) procBodies[currentProc].push_back(instr);
    }

    vector<ProcedureNode*> ordered = program->procedures;
    sort(ordered.begin(), ordered.end(), [](ProcedureNode* a, ProcedureNode* b) {
        return procedureLabel(a->name) < procedureLabel(b->name);
    });

    for (size_t i = 0; i < ordered.size(); ++i) {
        string label = procedureLabel(ordered[i]->name);
        emitProcedure(label, procBodies[label]);
        if (i + 1 != ordered.size()) lines_.push_back("");
    }
}

void AsmGenerator::print(ostream& out) const {
    for (size_t i = 0; i < lines_.size(); ++i) {
        out << lines_[i];
        if (i + 1 != lines_.size()) out << "\n";
    }
}
