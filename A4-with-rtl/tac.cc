#include "tac.h"
#include "ast.h"
#include <ostream>
#include <sstream>
#include <iomanip>

using namespace std;

// Trim fixed-point float text so RTL matches reference (e.g. 3.14 not 3.140000).
static string trimFloatLiteralString(string s) {
    if (s.find('.') == string::npos) return s;
    while (s.size() > 1 && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s;
}

// ─── TACInstr::print ─────────────────────────────────────────────────────────

void TACInstr::print(ostream& out) const {
    switch (kind) {
        // Binary arithmetic
        case ADD:    out << result << " = " << arg1 << " + "  << arg2; break;
        case SUB:    out << result << " = " << arg1 << " - "  << arg2; break;
        case MUL:    out << result << " = " << arg1 << " * "  << arg2; break;
        case DIV:    out << result << " = " << arg1 << " / "  << arg2; break;
        // Binary logical
        case AND_OP: out << result << " = " << arg1 << " && " << arg2; break;
        case OR_OP:  out << result << " = " << arg1 << " || " << arg2; break;
        // Relational
        case LT_OP:  out << result << " = " << arg1 << " < "  << arg2; break;
        case LE_OP:  out << result << " = " << arg1 << " <= " << arg2; break;
        case GT_OP:  out << result << " = " << arg1 << " > "  << arg2; break;
        case GE_OP:  out << result << " = " << arg1 << " >= " << arg2; break;
        case EQ_OP:  out << result << " = " << arg1 << " == " << arg2; break;
        case NE_OP:  out << result << " = " << arg1 << " != " << arg2; break;
        // Unary
        case NEG:    out << result << " = - " << arg1;                 break;
        case NOT_OP: out << result << " = ! " << arg1;                 break;
        // Copy
        case COPY:   out << result << " = " << arg1;                   break;
        // I/O
        case READ:   out << "read " << result;                         break;
        case WRITE:  out << "write " << arg1;                          break;
        // Control flow
        case LABEL:     out << arg1 << ":";                            break;
        case GOTO:      out << "goto " << arg1;                        break;
        case IF_GOTO:   out << "if(" << arg1 << ") goto " << arg2;     break;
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
    // Record global variable types
    for (auto& gv : program->globalVariables)
        varTypes_[gv.name] = gv.type;

    for (ProcedureNode* proc : program->procedures)
        generateProcedure(proc);
}

void TACGenerator::generateProcedure(ProcedureNode* proc) {
    // Record all variable types from this procedure for the RTL generator
    for (auto& param : proc->parameters)
        varTypes_[param.name] = param.type;
    for (auto& lv : proc->localVariables)
        varTypes_[lv.second] = lv.first;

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
    // Enough precision to distinguish literals; trim trailing zeros for clean TAC/RTL.
    ss << fixed << setprecision(6) << node->value;
    lastResult_ = trimFloatLiteralString(ss.str());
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

// ─── L4: Control-flow visitors (corrected label + negation allocation) ────────
//
// KEY RULE: allocate LEnd / LElse / negTemp AFTER buffering the then-branch
// so that labels/temps inside the body get lower numbers than the containing
// construct's own labels — matching the official compiler exactly.
//
// if (cond) body
//   [cond → condTemp]                 (into live stream)
//   buffer body → inner labels/temps  (allocated during buffer)
//   negTemp                            ← after body
//   LEnd                               ← after negTemp
//   assemble: not, if-goto, body, redundant-goto, LEnd:
void TACGenerator::visit(IfNode* node) {
    string condTemp = evalExpr(node->condition);

    vector<TACInstr> savedInstrs;
    swap(instrs_, savedInstrs);
    node->thenStmt->accept(this);
    vector<TACInstr> bodyInstrs;
    swap(instrs_, bodyInstrs);

    string negTemp = newTemp();    // after body temps
    string lEnd    = newLabel();   // after negTemp

    instrs_ = move(savedInstrs);
    emit(TACInstr::unary(TACInstr::NOT_OP, negTemp, condTemp));
    emit(TACInstr::ifGoto(negTemp, lEnd));
    for (auto& i : bodyInstrs) instrs_.push_back(i);
    emit(TACInstr::gotoInstr(lEnd));   // redundant goto — official emits it
    emit(TACInstr::label(lEnd));
}

// if-else:
//   [cond → condTemp]
//   buffer then → inner labels/temps
//   negTemp                    ← after then
//   LEnd, LElse                ← after negTemp (LEnd first → lower number)
//   buffer else → inner labels/temps
//   assemble
void TACGenerator::visit(IfElseNode* node) {
    string condTemp = evalExpr(node->condition);

    vector<TACInstr> savedInstrs;
    swap(instrs_, savedInstrs);
    node->thenStmt->accept(this);
    vector<TACInstr> trueInstrs;
    swap(instrs_, trueInstrs);

    string negTemp = newTemp();    // after then-branch temps
    string lEnd    = newLabel();   // first → lower number
    string lElse   = newLabel();   // second → higher number

    node->elseStmt->accept(this);
    vector<TACInstr> falseInstrs;
    swap(instrs_, falseInstrs);

    instrs_ = move(savedInstrs);
    emit(TACInstr::unary(TACInstr::NOT_OP, negTemp, condTemp));
    emit(TACInstr::ifGoto(negTemp, lElse));
    for (auto& i : trueInstrs) instrs_.push_back(i);
    emit(TACInstr::gotoInstr(lEnd));
    emit(TACInstr::label(lElse));
    for (auto& i : falseInstrs) instrs_.push_back(i);
    emit(TACInstr::label(lEnd));
}

// while:
//   LTest                      ← first (emitted immediately before condition)
//   [cond → condTemp]
//   buffer body → inner labels/temps
//   negTemp                    ← after body
//   LEnd                       ← after negTemp
//   assemble
// while:
//   Buffer condition separately, buffer body, THEN allocate lTest/lEnd.
//   This ensures all inner labels (from nested ifs/whiles) get lower numbers
//   than the containing while's own labels — matching the official compiler.
//
//   Assembly order: label(lTest), condInstrs, NOT, ifgoto(lEnd), bodyInstrs, goto(lTest), label(lEnd)
void TACGenerator::visit(WhileNode* node) {
    // Step 1: save all prior instrs, evaluate condition into a fresh buffer
    vector<TACInstr> prevInstrs;
    swap(instrs_, prevInstrs);

    string condTemp = evalExpr(node->condition);
    vector<TACInstr> condInstrs;
    swap(instrs_, condInstrs);   // condInstrs = condition instructions, instrs_ = []

    // Step 2: buffer body (inner labels allocated here → lower numbers)
    node->body->accept(this);
    vector<TACInstr> bodyInstrs;
    swap(instrs_, bodyInstrs);

    // Step 3: allocate labels AFTER all inner labels
    string negTemp = newTemp();
    string lTest   = newLabel();   // ← allocated after body, gets higher number
    string lEnd    = newLabel();

    // Step 4: restore and assemble
    instrs_ = move(prevInstrs);
    emit(TACInstr::label(lTest));
    for (auto& i : condInstrs) instrs_.push_back(i);
    emit(TACInstr::unary(TACInstr::NOT_OP, negTemp, condTemp));
    emit(TACInstr::ifGoto(negTemp, lEnd));
    for (auto& i : bodyInstrs) instrs_.push_back(i);
    emit(TACInstr::gotoInstr(lTest));
    emit(TACInstr::label(lEnd));
}

// do-while: no negation — loop back if condition is TRUE
// LStart:
//   [body]
//   [cond → condTemp]
//   if(condTemp) goto LStart
// void TACGenerator::visit(DoWhileNode* node) {
//     string lStart = newLabel();
//     emit(TACInstr::label(lStart));
//     node->body->accept(this);
//     string condTemp = evalExpr(node->condition);
//     emit(TACInstr::ifGoto(condTemp, lStart));
// }

void TACGenerator::visit(DoWhileNode* node) {
    // Save current instruction list
    vector<TACInstr> prevInstrs;
    swap(instrs_, prevInstrs);

    // Buffer the loop body
    node->body->accept(this);
    vector<TACInstr> bodyInstrs;
    swap(instrs_, bodyInstrs);

    // Buffer the condition evaluation
    string condTemp = evalExpr(node->condition);
    vector<TACInstr> condInstrs;
    swap(instrs_, condInstrs);

    // Allocate the start label after all inner labels
    string lStart = newLabel();

    // Restore previous instructions and assemble in correct order
    instrs_ = move(prevInstrs);
    emit(TACInstr::label(lStart));
    for (auto& i : bodyInstrs) instrs_.push_back(i);
    for (auto& i : condInstrs) instrs_.push_back(i);
    emit(TACInstr::ifGoto(condTemp, lStart));
}