#ifndef TAC_H
#define TAC_H

#include <map>
#include <ostream>
#include <string>
#include <set>
#include <vector>
#include "ast.h"

using namespace std;

class ASTVisitor;

struct TACInstr {
    enum Kind {
        ADD, SUB, MUL, DIV,
        NEG, NOT_OP, AND_OP, OR_OP,
        LT_OP, LE_OP, GT_OP, GE_OP, EQ_OP, NE_OP,
        COPY,
        READ,
        WRITE,
        LABEL,
        GOTO,
        IF_GOTO,
        CALL,
        RETURN,
        PROC_BEGIN,
        PROC_END,
        // L6: array/pointer ops
        ARRAY_LOAD,   // result = arr[idx]
        ARRAY_STORE,  // arr[idx] = src
        ADDR_OF,      // result = &var
        DEREF_LOAD,   // result = *ptr
        DEREF_STORE,  // *ptr = src
        READ_ARRAY    // read arr[idx]
    };

    Kind kind;
    string result;
    string arg1;
    string arg2;
    vector<string> args;

    static TACInstr binary(Kind k, const string& res, const string& a, const string& b) {
        return {k, res, a, b, {}};
    }
    static TACInstr unary(Kind k, const string& res, const string& a) {
        return {k, res, a, "", {}};
    }
    static TACInstr copy(const string& res, const string& a) {
        return {COPY, res, a, "", {}};
    }
    static TACInstr read(const string& var) {
        return {READ, var, "", "", {}};
    }
    static TACInstr write(const string& val) {
        return {WRITE, "", val, "", {}};
    }
    static TACInstr label(const string& l) {
        return {LABEL, "", l, "", {}};
    }
    static TACInstr gotoInstr(const string& l) {
        return {GOTO, "", l, "", {}};
    }
    static TACInstr ifGoto(const string& cond, const string& l) {
        return {IF_GOTO, "", cond, l, {}};
    }
    static TACInstr call(const string& res, const string& func, const vector<string>& callArgs) {
        return {CALL, res, func, "", callArgs};
    }
    static TACInstr ret(const string& val = "") {
        return {RETURN, "", val, "", {}};
    }
    static TACInstr procBegin(const string& name) {
        return {PROC_BEGIN, "", name, "", {}};
    }
    static TACInstr procEnd(const string& name) {
        return {PROC_END, "", name, "", {}};
    }
    // L6
    static TACInstr arrayLoad(const string& res, const string& arr, const string& idx) {
        return {ARRAY_LOAD, res, arr, idx, {}};
    }
    static TACInstr arrayStore(const string& arr, const string& idx, const string& src) {
        return {ARRAY_STORE, "", arr + "[" + idx + "]", src, {}};
    }
    static TACInstr addrOf(const string& res, const string& var) {
        return {ADDR_OF, res, var, "", {}};
    }
    static TACInstr derefLoad(const string& res, const string& ptr) {
        return {DEREF_LOAD, res, ptr, "", {}};
    }
    static TACInstr derefStore(const string& ptr, const string& src) {
        return {DEREF_STORE, "", ptr, src, {}};
    }
    static TACInstr readArray(const string& arr, const string& offset) {
        return {READ_ARRAY, "", arr, offset, {}};
    }

    void print(ostream& out) const;
};

class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;

    virtual void visit(NameNode* node) = 0;
    virtual void visit(NumberNode* node) = 0;
    virtual void visit(FloatNode* node) = 0;
    virtual void visit(StringNode* node) = 0;
    virtual void visit(FunctionCallNode* node) = 0;
    virtual void visit(ArithOpNode* node) = 0;
    virtual void visit(RelOpNode* node) = 0;
    virtual void visit(LogicalOpNode* node) = 0;
    virtual void visit(UnaryMinusNode* node) = 0;
    virtual void visit(NotNode* node) = 0;
    virtual void visit(TernaryNode* node) = 0;

    virtual void visit(ReadNode* node) = 0;
    virtual void visit(WriteNode* node) = 0;
    virtual void visit(AssignmentNode* node) = 0;
    virtual void visit(CallStatementNode* node) = 0;
    virtual void visit(ReturnNode* node) = 0;
    virtual void visit(SequenceNode* node) = 0;
    virtual void visit(IfNode* node) = 0;
    virtual void visit(IfElseNode* node) = 0;
    virtual void visit(WhileNode* node) = 0;
    virtual void visit(DoWhileNode* node) = 0;
    // L6
    virtual void visit(ArrayAccessNode* node) = 0;
    virtual void visit(AddrOfNode* node) = 0;
    virtual void visit(DerefNode* node) = 0;
    virtual void visit(ArrayAssignNode* node) = 0;
    virtual void visit(DerefAssignNode* node) = 0;
    virtual void visit(ReadArrayNode* node) = 0;
};

class TACGenerator : public ASTVisitor {
public:
    TACGenerator() = default;

    void generate(ProgramNode* program);
    void print(ostream& out) const;

    void visit(NameNode* node) override;
    void visit(NumberNode* node) override;
    void visit(FloatNode* node) override;
    void visit(StringNode* node) override;
    void visit(FunctionCallNode* node) override;
    void visit(ArithOpNode* node) override;
    void visit(RelOpNode* node) override;
    void visit(LogicalOpNode* node) override;
    void visit(UnaryMinusNode* node) override;
    void visit(NotNode* node) override;
    void visit(TernaryNode* node) override;

    void visit(ReadNode* node) override;
    void visit(WriteNode* node) override;
    void visit(AssignmentNode* node) override;
    void visit(CallStatementNode* node) override;
    void visit(ReturnNode* node) override;
    void visit(SequenceNode* node) override;
    void visit(IfNode* node) override;
    void visit(IfElseNode* node) override;
    void visit(WhileNode* node) override;
    void visit(DoWhileNode* node) override;
    // L6
    void visit(ArrayAccessNode* node) override;
    void visit(AddrOfNode* node) override;
    void visit(DerefNode* node) override;
    void visit(ArrayAssignNode* node) override;
    void visit(DerefAssignNode* node) override;
    void visit(ReadArrayNode* node) override;

    const vector<TACInstr>& instructions() const { return instrs_; }
    const map<string, DataType>& varTypes() const { return varTypes_; }
    const map<string, DataType>& valueTypes() const { return valueTypes_; }

    bool hasStatements() const;

private:
    vector<TACInstr> instrs_;
    map<string, DataType> varTypes_;
    map<string, DataType> valueTypes_;
    map<string, string> returnLabelMap_;
    set<string> emittedProcedures_;
    int tempCount_ = 0;
    int stempCount_ = 0;
    int labelCount_ = 0;
    string lastResult_;
    string currentProcLabel_;
    string currentReturnLabel_;
    string currentReturnSlot_;
    DataType currentProcReturnType_ = TYPE_VOID;

    static string varName(const string& n) { return n + "_"; }
    string scopedName(const string& name) const { return currentProcLabel_ + "::" + name; }

    string newTemp(DataType type);
    string newSTemp(DataType type);
    string newLabel();
    void emit(const TACInstr& instr) { instrs_.push_back(instr); }
    void recordVar(const string& name, DataType type);
    void ensureReturnTarget();
    void generateProcedure(ProcedureNode* proc);
    void reserveReturnLabels(ProgramNode* program);
    string evalExpr(ExpressionNode* expr);
    void emitCall(FunctionCallNode* node, bool keepResult);
};

#endif // TAC_H
