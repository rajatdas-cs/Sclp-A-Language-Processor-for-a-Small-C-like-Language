#include "tac.h"
#include "symbolTable.h"
#include <algorithm>
#include <functional>
#include <iomanip>
#include <sstream>
#include <utility>

using namespace std;

static string formatFloatLiteral(float value) {
    ostringstream out;
    out << fixed << setprecision(2) << value;
    return out.str();
}

static string joinArgs(const vector<string>& args) {
    string out;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i) out += ", ";
        out += args[i];
    }
    return out;
}

void TACInstr::print(ostream& out) const {
    const string pad = "    ";

    switch (kind) {
        case ADD:    out << pad << result << " = " << arg1 << " + "  << arg2; break;
        case SUB:    out << pad << result << " = " << arg1 << " - "  << arg2; break;
        case MUL:    out << pad << result << " = " << arg1 << " * "  << arg2; break;
        case DIV:    out << pad << result << " = " << arg1 << " / "  << arg2; break;
        case NEG:    out << pad << result << " = - " << arg1; break;
        case NOT_OP: out << pad << result << " = ! " << arg1; break;
        case AND_OP: out << pad << result << " = " << arg1 << " && " << arg2; break;
        case OR_OP:  out << pad << result << " = " << arg1 << " || " << arg2; break;
        case LT_OP:  out << pad << result << " = " << arg1 << " < "  << arg2; break;
        case LE_OP:  out << pad << result << " = " << arg1 << " <= " << arg2; break;
        case GT_OP:  out << pad << result << " = " << arg1 << " > "  << arg2; break;
        case GE_OP:  out << pad << result << " = " << arg1 << " >= " << arg2; break;
        case EQ_OP:  out << pad << result << " = " << arg1 << " == " << arg2; break;
        case NE_OP:  out << pad << result << " = " << arg1 << " != " << arg2; break;
        case COPY:   out << pad << result << " = " << arg1; break;
        case READ:   out << pad << "read " << result; break;
        case WRITE:  out << pad << "write " << arg1; break;
        case LABEL:  out << arg1 << ":"; break;
        case GOTO:   out << pad << "goto " << arg1; break;
        case IF_GOTO:out << pad << "if(" << arg1 << ") goto " << arg2; break;
        case CALL:
            out << pad;
            if (!result.empty()) out << result << " = ";
            out << arg1 << "(" << joinArgs(args) << ")";
            break;
        case RETURN:
            out << pad << "return";
            if (!arg1.empty()) out << " " << arg1;
            break;
        case PROC_BEGIN:
            out << "**PROCEDURE: " << arg1 << "\n"
                << "**BEGIN: Three Address Code Statements";
            break;
        case PROC_END:
            out << "**END: Three Address Code Statements";
            break;
        case ARRAY_LOAD:  out << pad << result << " = " << arg1 << "[" << arg2 << "]"; break;
        case ARRAY_STORE: {
            // arg1 encoded as "arr[idx]", arg2 = src
            string encoded = arg1;
            out << pad << encoded << " = " << arg2;
            break;
        }
        case ADDR_OF:     out << pad << result << " = &" << arg1; break;
        case DEREF_LOAD:  out << pad << result << " = *" << arg1; break;
        case DEREF_STORE: out << pad << "*" << arg1 << " = " << arg2; break;
        case READ_ARRAY:  out << pad << "read " << arg1 << "[" << arg2 << "]"; break;
    }
    out << "\n";
}

string TACGenerator::newTemp(DataType type) {
    string name = "temp" + to_string(tempCount_++);
    valueTypes_[scopedName(name)] = type;
    return name;
}

string TACGenerator::newSTemp(DataType type) {
    string name = "stemp" + to_string(stempCount_++);
    valueTypes_[scopedName(name)] = type;
    return name;
}

string TACGenerator::newLabel() {
    return "Label" + to_string(labelCount_++);
}

void TACGenerator::recordVar(const string& name, DataType type) {
    string v = varName(name);
    if (currentProcLabel_.empty()) {
        varTypes_[name] = type;
        valueTypes_[v] = type;
    } else {
        valueTypes_[scopedName(v)] = type;
    }
}

void TACGenerator::ensureReturnTarget() {
    if (!currentReturnLabel_.empty()) return;
    auto it = returnLabelMap_.find(currentProcLabel_);
    if (it != returnLabelMap_.end()) currentReturnLabel_ = it->second;
    else currentReturnLabel_ = newLabel();
}

void TACGenerator::reserveReturnLabels(ProgramNode* program) {
    vector<ProcedureNode*> ordered = program->procedures;
    sort(ordered.begin(), ordered.end(), [](ProcedureNode* a, ProcedureNode* b) {
        ProcedureSignature* pa = globalSymbolTable->lookupProcedure(a->name);
        ProcedureSignature* pb = globalSymbolTable->lookupProcedure(b->name);
        int la = pa ? pa->lineNumber : 0;
        int lb = pb ? pb->lineNumber : 0;
        return la < lb;
    });

    for (ProcedureNode* proc : ordered) {
        if (proc->returnType == TYPE_VOID) continue;
        returnLabelMap_[procedureLabel(proc->name)] = newLabel();
    }
}

void TACGenerator::generate(ProgramNode* program) {
    instrs_.clear();
    varTypes_.clear();
    valueTypes_.clear();
    returnLabelMap_.clear();
    emittedProcedures_.clear();
    tempCount_ = 0;
    stempCount_ = 0;
    labelCount_ = 0;

    for (const auto& gv : program->globalVariables) recordVar(gv.name, gv.type);
    reserveReturnLabels(program);
    vector<ProcedureNode*> ordered = program->procedures;
    sort(ordered.begin(), ordered.end(), [](ProcedureNode* a, ProcedureNode* b) {
        return procedureLabel(a->name) < procedureLabel(b->name);
    });

    for (ProcedureNode* proc : ordered) generateProcedure(proc);
}

void TACGenerator::generateProcedure(ProcedureNode* proc) {
    tempCount_ = 0;
    stempCount_ = 0;
    currentProcLabel_ = procedureLabel(proc->name);
    currentReturnLabel_.clear();
    currentReturnSlot_.clear();
    currentProcReturnType_ = proc->returnType;
    if (currentProcReturnType_ != TYPE_VOID) {
        currentReturnSlot_ = newSTemp(currentProcReturnType_);
        ensureReturnTarget();
    }

    for (const auto& param : proc->parameters) recordVar(param.name, param.type);
    for (const auto& local : proc->localVariables) recordVar(local.name, local.type);

    vector<TACInstr> savedInstrs;
    swap(instrs_, savedInstrs);

    if (proc->body) proc->body->accept(this);
    if (!currentReturnLabel_.empty()) {
        emit(TACInstr::label(currentReturnLabel_));
        emit(TACInstr::ret(currentReturnSlot_));
    }

    vector<TACInstr> procInstrs;
    swap(instrs_, procInstrs);
    instrs_ = std::move(savedInstrs);

    if (procInstrs.empty()) return;

    emittedProcedures_.insert(currentProcLabel_);
    emit(TACInstr::procBegin(currentProcLabel_));
    for (const TACInstr& instr : procInstrs) instrs_.push_back(instr);
    emit(TACInstr::procEnd(currentProcLabel_));
}

string TACGenerator::evalExpr(ExpressionNode* expr) {
    expr->accept(this);
    return lastResult_;
}

void TACGenerator::emitCall(FunctionCallNode* node, bool keepResult) {
    vector<string> args;
    for (ExpressionNode* arg : node->arguments) args.push_back(evalExpr(arg));

    string result;
    if (keepResult && node->getType() != TYPE_VOID) result = newTemp(node->getType());
    emit(TACInstr::call(result, procedureLabel(node->functionName), args));
    lastResult_ = result;
}

void TACGenerator::visit(NameNode* node) {
    lastResult_ = varName(node->name);
}

void TACGenerator::visit(NumberNode* node) {
    lastResult_ = to_string(node->value);
}

void TACGenerator::visit(FloatNode* node) {
    lastResult_ = formatFloatLiteral(node->value);
}

void TACGenerator::visit(StringNode* node) {
    lastResult_ = node->value;
}

void TACGenerator::visit(FunctionCallNode* node) {
    emitCall(node, true);
}

void TACGenerator::visit(ArithOpNode* node) {
    string lhs = evalExpr(node->left);
    string rhs = evalExpr(node->right);
    string out = newTemp(node->getType());

    TACInstr::Kind kind = TACInstr::DIV;
    if (node->op == "Plus") kind = TACInstr::ADD;
    else if (node->op == "Minus") kind = TACInstr::SUB;
    else if (node->op == "Mult") kind = TACInstr::MUL;

    emit(TACInstr::binary(kind, out, lhs, rhs));
    lastResult_ = out;
}

void TACGenerator::visit(RelOpNode* node) {
    string lhs = evalExpr(node->left);
    string rhs = evalExpr(node->right);
    string out = newTemp(TYPE_BOOL);

    TACInstr::Kind kind = TACInstr::NE_OP;
    if (node->op == "LT") kind = TACInstr::LT_OP;
    else if (node->op == "LE") kind = TACInstr::LE_OP;
    else if (node->op == "GT") kind = TACInstr::GT_OP;
    else if (node->op == "GE") kind = TACInstr::GE_OP;
    else if (node->op == "EQ") kind = TACInstr::EQ_OP;

    emit(TACInstr::binary(kind, out, lhs, rhs));
    lastResult_ = out;
}

void TACGenerator::visit(LogicalOpNode* node) {
    string lhs = evalExpr(node->left);
    string rhs = evalExpr(node->right);
    string out = newTemp(TYPE_BOOL);
    emit(TACInstr::binary(node->op == "AND" ? TACInstr::AND_OP : TACInstr::OR_OP, out, lhs, rhs));
    lastResult_ = out;
}

void TACGenerator::visit(UnaryMinusNode* node) {
    string value = evalExpr(node->operand);
    string out = newTemp(node->getType());
    emit(TACInstr::unary(TACInstr::NEG, out, value));
    lastResult_ = out;
}

void TACGenerator::visit(NotNode* node) {
    string value = evalExpr(node->operand);
    string out = newTemp(TYPE_BOOL);
    emit(TACInstr::unary(TACInstr::NOT_OP, out, value));
    lastResult_ = out;
}

void TACGenerator::visit(TernaryNode* node) {
    string lFalse = newLabel();
    string lEnd = newLabel();
    string cond = evalExpr(node->condition);
    string result = newSTemp(node->getType());

    vector<TACInstr> saved;
    swap(instrs_, saved);

    string trueValue = evalExpr(node->trueExpr);
    vector<TACInstr> trueInstrs;
    swap(instrs_, trueInstrs);

    string falseValue = evalExpr(node->falseExpr);
    vector<TACInstr> falseInstrs;
    swap(instrs_, falseInstrs);

    string neg = newTemp(TYPE_BOOL);

    instrs_ = std::move(saved);
    emit(TACInstr::unary(TACInstr::NOT_OP, neg, cond));
    emit(TACInstr::ifGoto(neg, lFalse));
    for (const TACInstr& instr : trueInstrs) instrs_.push_back(instr);
    emit(TACInstr::copy(result, trueValue));
    emit(TACInstr::gotoInstr(lEnd));
    emit(TACInstr::label(lFalse));
    for (const TACInstr& instr : falseInstrs) instrs_.push_back(instr);
    emit(TACInstr::copy(result, falseValue));
    emit(TACInstr::label(lEnd));
    lastResult_ = result;
}

void TACGenerator::visit(ReadNode* node) {
    emit(TACInstr::read(varName(node->variableName)));
}

void TACGenerator::visit(WriteNode* node) {
    string value = evalExpr(node->expression);
    emit(TACInstr::write(value));
}

void TACGenerator::visit(AssignmentNode* node) {
    string value = evalExpr(node->expression);
    emit(TACInstr::copy(varName(node->variableName), value));
}

void TACGenerator::visit(CallStatementNode* node) {
    emitCall(node->call, false);
}

void TACGenerator::visit(ReturnNode* node) {
    ensureReturnTarget();
    if (node->expression && currentProcReturnType_ != TYPE_VOID) {
        string value = evalExpr(node->expression);
        emit(TACInstr::copy(currentReturnSlot_, value));
    }
    emit(TACInstr::gotoInstr(currentReturnLabel_));
}

void TACGenerator::visit(SequenceNode* node) {
    for (StatementNode* stmt : node->statements) stmt->accept(this);
}

void TACGenerator::visit(IfNode* node) {
    string cond = evalExpr(node->condition);

    vector<TACInstr> saved;
    swap(instrs_, saved);
    node->thenStmt->accept(this);
    vector<TACInstr> body;
    swap(instrs_, body);

    string neg = newTemp(TYPE_BOOL);
    string lEnd = newLabel();

    instrs_ = std::move(saved);
    emit(TACInstr::unary(TACInstr::NOT_OP, neg, cond));
    emit(TACInstr::ifGoto(neg, lEnd));
    for (const TACInstr& instr : body) instrs_.push_back(instr);
    emit(TACInstr::gotoInstr(lEnd));
    emit(TACInstr::label(lEnd));
}

void TACGenerator::visit(IfElseNode* node) {
    string cond = evalExpr(node->condition);

    vector<TACInstr> saved;
    swap(instrs_, saved);
    node->thenStmt->accept(this);
    vector<TACInstr> thenInstrs;
    swap(instrs_, thenInstrs);

    string neg = newTemp(TYPE_BOOL);
    string lEnd = newLabel();
    string lElse = newLabel();

    node->elseStmt->accept(this);
    vector<TACInstr> elseInstrs;
    swap(instrs_, elseInstrs);

    instrs_ = std::move(saved);
    emit(TACInstr::unary(TACInstr::NOT_OP, neg, cond));
    emit(TACInstr::ifGoto(neg, lElse));
    for (const TACInstr& instr : thenInstrs) instrs_.push_back(instr);
    emit(TACInstr::gotoInstr(lEnd));
    emit(TACInstr::label(lElse));
    for (const TACInstr& instr : elseInstrs) instrs_.push_back(instr);
    emit(TACInstr::label(lEnd));
}

void TACGenerator::visit(WhileNode* node) {
    vector<TACInstr> saved;
    swap(instrs_, saved);

    string cond = evalExpr(node->condition);
    vector<TACInstr> condInstrs;
    swap(instrs_, condInstrs);

    node->body->accept(this);
    vector<TACInstr> bodyInstrs;
    swap(instrs_, bodyInstrs);

    string neg = newTemp(TYPE_BOOL);
    string lTest = newLabel();
    string lEnd = newLabel();

    instrs_ = std::move(saved);
    emit(TACInstr::label(lTest));
    for (const TACInstr& instr : condInstrs) instrs_.push_back(instr);
    emit(TACInstr::unary(TACInstr::NOT_OP, neg, cond));
    emit(TACInstr::ifGoto(neg, lEnd));
    for (const TACInstr& instr : bodyInstrs) instrs_.push_back(instr);
    emit(TACInstr::gotoInstr(lTest));
    emit(TACInstr::label(lEnd));
}

void TACGenerator::visit(DoWhileNode* node) {
    vector<TACInstr> saved;
    swap(instrs_, saved);

    node->body->accept(this);
    vector<TACInstr> bodyInstrs;
    swap(instrs_, bodyInstrs);

    string cond = evalExpr(node->condition);
    vector<TACInstr> condInstrs;
    swap(instrs_, condInstrs);

    string lStart = newLabel();

    instrs_ = std::move(saved);
    emit(TACInstr::label(lStart));
    for (const TACInstr& instr : bodyInstrs) instrs_.push_back(instr);
    for (const TACInstr& instr : condInstrs) instrs_.push_back(instr);
    emit(TACInstr::ifGoto(cond, lStart));
}

void TACGenerator::print(ostream& out) const {
    for (const TACInstr& instr : instrs_) instr.print(out);
}

bool TACGenerator::hasStatements() const {
    for (const TACInstr& instr : instrs_) {
        if (instr.kind != TACInstr::PROC_BEGIN && instr.kind != TACInstr::PROC_END) return true;
    }
    return false;
}

// ─── L6: Array / Pointer TAC visitors ────────────────────────────────────────

// Helper: compute byte offset = index * elemSize
static string computeOffset(TACGenerator* gen, const string& idxVal, int elemSize,
                             vector<TACInstr>& out, int& tempCount) {
    // We need to emit into gen's instrs_ which we access via the gen pointer.
    // Use a lambda-friendly approach: just use the generator's emit.
    (void)out; (void)tempCount;
    return idxVal; // unused – handled inline in visitors
}

// Helper: emit row-major flat byte offset for N-D array
// offset = (i0*d1*d2*...*dN-1 + i1*d2*...*dN-1 + ... + iN-1) * elemSize
static string emitFlatOffset(TACGenerator* gen,
                              const vector<ExpressionNode*>& indices,
                              const vector<int>& dims,
                              int elemSize,
                              function<string(ExpressionNode*)> eval,
                              function<string(DataType)> newTmp,
                              function<void(const TACInstr&)> emit_fn) {
    // stride[k] = dims[k+1]*...*dims[N-1]*elemSize
    int N = (int)indices.size();
    vector<int> stride(N, elemSize);
    for (int k = N - 2; k >= 0; --k)
        stride[k] = stride[k + 1] * dims[k + 1];

    string offset = "";
    for (int k = 0; k < N; ++k) {
        string idxVal = eval(indices[k]);
        string term;
        if (stride[k] == 1) {
            term = idxVal;
        } else {
            term = newTmp(TYPE_INT);
            emit_fn(TACInstr::binary(TACInstr::MUL, term, idxVal, to_string(stride[k])));
        }
        if (offset.empty()) {
            offset = term;
        } else {
            string sum = newTmp(TYPE_INT);
            emit_fn(TACInstr::binary(TACInstr::ADD, sum, offset, term));
            offset = sum;
        }
    }
    return offset;
}

void TACGenerator::visit(ArrayAccessNode* node) {
    auto eval_fn   = [&](ExpressionNode* e) { return evalExpr(e); };
    auto newTmp_fn = [&](DataType t) { return newTemp(t); };
    auto emit_fn   = [&](const TACInstr& i) { emit(i); };

    string offset = emitFlatOffset(this, node->indices, node->dims,
                                   dataTypeSize(node->elemType),
                                   eval_fn, newTmp_fn, emit_fn);

    string result = newTemp(node->elemType);
    emit(TACInstr::arrayLoad(result, varName(node->arrayName), offset));
    lastResult_ = result;
}

void TACGenerator::visit(AddrOfNode* node) {
    string result = newTemp(TYPE_INT);
    emit(TACInstr::addrOf(result, varName(node->varName)));
    lastResult_ = result;
}

void TACGenerator::visit(DerefNode* node) {
    string ptrVal = evalExpr(node->ptr);
    string result = newTemp(node->exprType);
    emit(TACInstr::derefLoad(result, ptrVal));
    lastResult_ = result;
}

void TACGenerator::visit(ArrayAssignNode* node) {
    auto eval_fn   = [&](ExpressionNode* e) { return evalExpr(e); };
    auto newTmp_fn = [&](DataType t) { return newTemp(t); };
    auto emit_fn   = [&](const TACInstr& i) { emit(i); };

    string offset = emitFlatOffset(this, node->indices, node->dims,
                                   dataTypeSize(node->elemType),
                                   eval_fn, newTmp_fn, emit_fn);
    string src = evalExpr(node->value);
    emit(TACInstr::arrayStore(varName(node->arrayName), offset, src));
}

void TACGenerator::visit(DerefAssignNode* node) {
    string ptrVal = evalExpr(node->ptr);
    string src    = evalExpr(node->value);
    emit(TACInstr::derefStore(ptrVal, src));
}

void TACGenerator::visit(ReadArrayNode* node) {
    auto eval_fn   = [&](ExpressionNode* e) { return evalExpr(e); };
    auto newTmp_fn = [&](DataType t) { return newTemp(t); };
    auto emit_fn   = [&](const TACInstr& i) { emit(i); };

    string offset = emitFlatOffset(this, node->indices, node->dims,
                                   dataTypeSize(node->elemType),
                                   eval_fn, newTmp_fn, emit_fn);
    emit(TACInstr::readArray(varName(node->arrayName), offset));
}
