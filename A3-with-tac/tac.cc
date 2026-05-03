#include "tac.h"
#include "ast.h"
#include <ostream>
#include <sstream>

using namespace std;

// ─── TACInstr::print ─────────────────────────────────────────────────────────

void TACInstr::print(ostream& out) const {
    switch (kind) {
        // Binary arithmetic
        case ADD:    out << "    " << result << " = " << arg1 << " + "  << arg2; break;
        case SUB:    out << "    " << result << " = " << arg1 << " - "  << arg2; break;
        case MUL:    out << "    " << result << " = " << arg1 << " * "  << arg2; break;
        case DIV:    out << "    " << result << " = " << arg1 << " / "  << arg2; break;
        // Binary logical
        case AND_OP: out << "    " << result << " = " << arg1 << " && " << arg2; break;
        case OR_OP:  out << "    " << result << " = " << arg1 << " || " << arg2; break;
        // Relational
        case LT_OP:  out << "    " << result << " = " << arg1 << " < "  << arg2; break;
        case LE_OP:  out << "    " << result << " = " << arg1 << " <= " << arg2; break;
        case GT_OP:  out << "    " << result << " = " << arg1 << " > "  << arg2; break;
        case GE_OP:  out << "    " << result << " = " << arg1 << " >= " << arg2; break;
        case EQ_OP:  out << "    " << result << " = " << arg1 << " == " << arg2; break;
        case NE_OP:  out << "    " << result << " = " << arg1 << " != " << arg2; break;
        // Unary
        case NEG:    out << "    " << result << " = -" << arg1;                  break;
        case NOT_OP: out << "    " << result << " = ! " << arg1;                 break;
        // Copy
        case COPY:   out << "    " << result << " = " << arg1;                   break;
        // I/O
        case READ:   out << "    read "  << result;                              break;
        case WRITE:  out << "    write " << arg1;                                break;
        // Control flow
        case LABEL:     out << arg1 << ":";                                      break;
        case GOTO:      out << "    goto " << arg1;                              break;
        case IF_GOTO:   out << "    if(" << arg1 << ") goto " << arg2;           break;
        // Procedure boundaries
        case PROC_BEGIN:
            out << "**PROCEDURE: " << arg1 << "\n"
                << "**BEGIN: Three Address Code Statements";
            break;
        case PROC_END:
            out << "**END: Three Address Code Statements";
            break;
    }
    out << "\n";
}

// ─── Entry point ─────────────────────────────────────────────────────────────

void TACGenerator::generate(ProgramNode* program) {
    for (ProcedureNode* proc : program->procedures) {
        generateProcedure(proc);
    }
}

void TACGenerator::generateProcedure(ProcedureNode* proc) {
    emit(TACInstr::procBegin(proc->name));
    if (proc->body) proc->body->accept(this);
    emit(TACInstr::procEnd(proc->name));
}

// ─── Expression visitors ──────────────────────────────────────────────────────

// CHANGE 4: source variables get a trailing underscore
void TACGenerator::visit(NameNode* node) {
    lastResult_ = varName(node->name);
}

void TACGenerator::visit(NumberNode* node) {
    lastResult_ = to_string(node->value);
}

void TACGenerator::visit(FloatNode* node) {
    ostringstream ss;
    ss << node->value;
    lastResult_ = ss.str();
}

void TACGenerator::visit(StringNode* node) {
    lastResult_ = node->value;
}

void TACGenerator::visit(ArithOpNode* node) {
    string l = evalExpr(node->left);
    string r = evalExpr(node->right);
    string t = newTemp();

    TACInstr::Kind k;
    if      (node->op == "Plus")  k = TACInstr::ADD;
    else if (node->op == "Minus") k = TACInstr::SUB;
    else if (node->op == "Mult")  k = TACInstr::MUL;
    else                          k = TACInstr::DIV;

    emit(TACInstr::binary(k, t, l, r));
    lastResult_ = t;
}

void TACGenerator::visit(RelOpNode* node) {
    string l = evalExpr(node->left);
    string r = evalExpr(node->right);
    string t = newTemp();

    TACInstr::Kind k;
    if      (node->op == "LT") k = TACInstr::LT_OP;
    else if (node->op == "LE") k = TACInstr::LE_OP;
    else if (node->op == "GT") k = TACInstr::GT_OP;
    else if (node->op == "GE") k = TACInstr::GE_OP;
    else if (node->op == "EQ") k = TACInstr::EQ_OP;
    else                       k = TACInstr::NE_OP;

    emit(TACInstr::binary(k, t, l, r));
    lastResult_ = t;
}

void TACGenerator::visit(LogicalOpNode* node) {
    string l = evalExpr(node->left);
    string r = evalExpr(node->right);
    string t = newTemp();
    TACInstr::Kind k = (node->op == "AND") ? TACInstr::AND_OP : TACInstr::OR_OP;
    emit(TACInstr::binary(k, t, l, r));
    lastResult_ = t;
}

void TACGenerator::visit(UnaryMinusNode* node) {
    string operand = evalExpr(node->operand);
    string t = newTemp();
    emit(TACInstr::unary(TACInstr::NEG, t, operand));
    lastResult_ = t;
}

void TACGenerator::visit(NotNode* node) {
    string operand = evalExpr(node->operand);
    string t = newTemp();
    emit(TACInstr::unary(TACInstr::NOT_OP, t, operand));
    lastResult_ = t;
}

// Ternary uses DEFERRED/BUFFERED emission so that:
//
//   stemp allocation is PRE-ORDER  (outer stemp before any inner stemps)
//   negation temp is allocated LAST (after recursing into both branches,
//                                    so it gets the highest number in the subtree)
//   instructions are buffered per-branch then assembled in execution order
//
// Algorithm:
//   1. evalExpr(condition)  → condTemp      [emits condition instrs into main]
//   2. newSTemp()           → sResult       [pre-order: outer stemp first]
//   3. collect true-branch instrs into trueInstrs, get trueResult
//   4. collect false-branch instrs into falseInstrs, get falseResult
//   5. newTemp()            → negTemp       [AFTER all branch temps, so highest #]
//   6. assemble final emission order:
//        negTemp = ! condTemp
//        if(negTemp) goto LFalse
//        [trueInstrs]
//        sResult = trueResult
//        goto LEnd
//        LFalse:
//        [falseInstrs]
//        sResult = falseResult
//        LEnd:
//
void TACGenerator::visit(TernaryNode* node) {
    string lFalse = newLabel();
    string lEnd   = newLabel();

    // Step 1: evaluate condition — emits condition instructions into instrs_
    string condTemp = evalExpr(node->condition);

    // Step 2: allocate stemp PRE-ORDER (before any inner stemps)
    string sResult = newSTemp();

    // Step 3: collect true-branch instructions into a separate buffer
    //         by swapping instrs_ out, recursing, then swapping back
    vector<TACInstr> condInstrs;
    swap(instrs_, condInstrs);          // condInstrs now holds condition instrs
                                        // instrs_ is now empty

    string trueResult = evalExpr(node->trueExpr);
    vector<TACInstr> trueInstrs;
    swap(instrs_, trueInstrs);          // trueInstrs holds true-branch instrs
                                        // instrs_ is empty again

    // Step 4: collect false-branch instructions
    string falseResult = evalExpr(node->falseExpr);
    vector<TACInstr> falseInstrs;
    swap(instrs_, falseInstrs);         // falseInstrs holds false-branch instrs
                                        // instrs_ is empty

    // Step 5: allocate negation temp LAST — after all inner temps consumed
    string negTemp = newTemp();

    // Step 6: restore condition instrs, then assemble in execution order
    instrs_ = move(condInstrs);

    emit(TACInstr::unary(TACInstr::NOT_OP, negTemp, condTemp));  // negTemp = ! condTemp
    emit(TACInstr::ifGoto(negTemp, lFalse));                      // if(negTemp) goto LFalse

    // True branch
    for (auto& i : trueInstrs) instrs_.push_back(i);
    emit(TACInstr::copy(sResult, trueResult));
    emit(TACInstr::gotoInstr(lEnd));

    // False branch
    emit(TACInstr::label(lFalse));
    for (auto& i : falseInstrs) instrs_.push_back(i);
    emit(TACInstr::copy(sResult, falseResult));

    emit(TACInstr::label(lEnd));
    lastResult_ = sResult;
}

// ─── Statement visitors ───────────────────────────────────────────────────────

// CHANGE 4: variable name gets underscore suffix
void TACGenerator::visit(ReadNode* node) {
    emit(TACInstr::read(varName(node->variableName)));
}

void TACGenerator::visit(WriteNode* node) {
    string val = evalExpr(node->expression);
    emit(TACInstr::write(val));
}

// CHANGE 4: LHS variable gets underscore suffix
void TACGenerator::visit(AssignmentNode* node) {
    string rhs = evalExpr(node->expression);
    emit(TACInstr::copy(varName(node->variableName), rhs));
}

void TACGenerator::visit(SequenceNode* node) {
    for (StatementNode* stmt : node->statements) {
        stmt->accept(this);
    }
}

// ─── Print ───────────────────────────────────────────────────────────────────

void TACGenerator::print(ostream& out) const {
    for (const TACInstr& instr : instrs_) {
        instr.print(out);
    }
}
