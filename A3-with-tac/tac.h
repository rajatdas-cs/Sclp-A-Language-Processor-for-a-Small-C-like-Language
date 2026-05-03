#ifndef TAC_H
#define TAC_H

#include <string>
#include <vector>
#include <ostream>
#include "ast.h"

using namespace std;

class ASTVisitor;
class TACGenerator;

// ─── TAC Instruction ─────────────────────────────────────────────────────────
struct TACInstr {
    enum Kind {
        // Arithmetic / logical
        ADD, SUB, MUL, DIV,
        NEG,            // result = -arg1
        NOT_OP,         // result = !arg1
        AND_OP,         // result = arg1 && arg2
        OR_OP,          // result = arg1 || arg2
        // Relational
        LT_OP, LE_OP, GT_OP, GE_OP, EQ_OP, NE_OP,
        // Copy
        COPY,           // result = arg1
        // I/O
        READ,           // read result
        WRITE,          // write arg1
        // Control flow
        LABEL,          // LabelN:
        GOTO,           // goto LabelN
        IF_GOTO,        // if(arg1) goto arg2   — jump if TRUE (arg1 is already negated at call site)
        // Procedure boundaries
        PROC_BEGIN,     // **PROCEDURE: name  +  **BEGIN: Three Address Code Statements
        PROC_END,       // **END: Three Address Code Statements
    };

    Kind   kind;
    string result;  // destination / label name
    string arg1;    // first operand / label / proc name
    string arg2;    // second operand / jump target

    // Convenience constructors
    static TACInstr binary(Kind k, string res, string a, string b) { return {k, res, a, b}; }
    static TACInstr unary (Kind k, string res, string a)           { return {k, res, a, ""}; }
    static TACInstr copy  (string res, string a)                   { return {COPY, res, a, ""}; }
    static TACInstr read  (string var)                             { return {READ, var, "", ""}; }
    static TACInstr write (string val)                             { return {WRITE, "", val, ""}; }
    static TACInstr label (string l)                               { return {LABEL, "", l, ""}; }
    static TACInstr gotoInstr(string l)                            { return {GOTO, "", l, ""}; }
    // Jump if arg1 is true
    static TACInstr ifGoto(string cond, string l)                  { return {IF_GOTO, "", cond, l}; }
    static TACInstr procBegin(string name)                         { return {PROC_BEGIN, "", name, ""}; }
    static TACInstr procEnd  (string name)                         { return {PROC_END,   "", name, ""}; }

    void print(ostream& out) const;
};

// ─── Visitor interface ────────────────────────────────────────────────────────
class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;

    virtual void visit(NameNode*       node) = 0;
    virtual void visit(NumberNode*     node) = 0;
    virtual void visit(FloatNode*      node) = 0;
    virtual void visit(StringNode*     node) = 0;
    virtual void visit(ArithOpNode*    node) = 0;
    virtual void visit(RelOpNode*      node) = 0;
    virtual void visit(LogicalOpNode*  node) = 0;
    virtual void visit(UnaryMinusNode* node) = 0;
    virtual void visit(NotNode*        node) = 0;
    virtual void visit(TernaryNode*    node) = 0;

    virtual void visit(ReadNode*       node) = 0;
    virtual void visit(WriteNode*      node) = 0;
    virtual void visit(AssignmentNode* node) = 0;
    virtual void visit(SequenceNode*   node) = 0;
};

// ─── TAC Generator ───────────────────────────────────────────────────────────
class TACGenerator : public ASTVisitor {
public:
    TACGenerator() : tempCount_(0), stempCount_(0), labelCount_(0) {}

    void generate(ProgramNode* program);
    void print(ostream& out) const;

    void visit(NameNode*       node) override;
    void visit(NumberNode*     node) override;
    void visit(FloatNode*      node) override;
    void visit(StringNode*     node) override;
    void visit(ArithOpNode*    node) override;
    void visit(RelOpNode*      node) override;
    void visit(LogicalOpNode*  node) override;
    void visit(UnaryMinusNode* node) override;
    void visit(NotNode*        node) override;
    void visit(TernaryNode*    node) override;

    void visit(ReadNode*       node) override;
    void visit(WriteNode*      node) override;
    void visit(AssignmentNode* node) override;
    void visit(SequenceNode*   node) override;

private:
    vector<TACInstr> instrs_;
    int tempCount_;   // counter for computation temps:  temp0, temp1, ...
    int stempCount_;  // counter for select temps:        stemp0, stemp1, ...
    int labelCount_;  // counter for labels:              Label0, Label1, ...

    string lastResult_;

    // Computation temp  — intermediate arithmetic / relational results
    string newTemp()  { return "temp"  + to_string(tempCount_++);  }
    // Select temp       — holds the chosen branch value of a ternary
    string newSTemp() { return "stemp" + to_string(stempCount_++); }
    // Label
    string newLabel() { return "Label" + to_string(labelCount_++); }

    void emit(TACInstr i) { instrs_.push_back(i); }

    void generateProcedure(ProcedureNode* proc);

    // Visit an expression and return its result operand
    string evalExpr(ExpressionNode* expr) {
        expr->accept(this);
        return lastResult_;
    }

    // Append underscore to source-variable names so they are visually
    // distinct from compiler-generated temps in the TAC output.
    static string varName(const string& n) { return n + "_"; }
};

#endif // TAC_H
