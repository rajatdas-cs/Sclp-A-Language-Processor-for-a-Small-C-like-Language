#ifndef AST_H
#define AST_H

#include <string>
#include <vector>
#include <iostream>

using namespace std;

class SymbolTable;
class TypeChecker;
class ASTVisitor;   // visitor interface lives in tac.h – forward declare here
// Forward declarations
class ASTNode;
class ExpressionNode;
class StatementNode;

// Data types
enum DataType {
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_BOOL,
    TYPE_STRING,
    TYPE_VOID
};

string dataTypeToString(DataType type);
string procedureLabel(const string& name);
int dataTypeSize(DataType type);

// AST Node Types
enum NodeType {
    NODE_READ,
    NODE_WRITE,
    NODE_ASSIGNMENT,
    NODE_CALL_STMT,
    NODE_RETURN,
    NODE_SEQUENCE,
    NODE_NAME,
    NODE_NUMBER,
    NODE_FLOAT_NUM,
    NODE_STRING_CONST,
    NODE_FUNC_CALL,
    NODE_ARITH_OP,
    NODE_REL_OP,
    NODE_LOGICAL_OP,
    NODE_UNARY_MINUS,
    NODE_NOT,
    NODE_TERNARY,
    // L4: control flow
    NODE_IF,
    NODE_IF_ELSE,
    NODE_WHILE,
    NODE_DO_WHILE
};

// Base AST Node
class ASTNode {
public:
    NodeType nodeType;
    virtual ~ASTNode() {}
    virtual void print(int indent = 0) = 0;
    virtual bool typeCheck() = 0;
    // Visitor dispatch – every concrete node implements this as: v->visit(this)
    virtual void accept(ASTVisitor* v) = 0;
protected:
    void printIndent(int indent);
};

// Expression Node - NOW WITH TYPE!
class ExpressionNode : public ASTNode {
public:
    DataType exprType;  // NEW: Type of this expression
    
    ExpressionNode() : exprType(TYPE_INT) {}
    virtual ~ExpressionNode() {}
    
    DataType getType() { return exprType; }
    void setType(DataType t) { exprType = t; }
    
    virtual bool typeCheck() override = 0;
};

// Name (Variable) Node
class NameNode : public ExpressionNode {
public:
    string name;
    DataType dataType;
    
    NameNode(string n, DataType dt = TYPE_INT) : name(n), dataType(dt) {
        nodeType = NODE_NAME;
        exprType = dt;
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Number (Integer) Node
class NumberNode : public ExpressionNode {
public:
    int value;
    
    NumberNode(int v) : value(v) {
        nodeType = NODE_NUMBER;
        exprType = TYPE_INT;
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Float Number Node
class FloatNode : public ExpressionNode {
public:
    float value;
    
    FloatNode(float v) : value(v) {
        nodeType = NODE_FLOAT_NUM;
        exprType = TYPE_FLOAT;
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// String Constant Node
class StringNode : public ExpressionNode {
public:
    string value;
    
    StringNode(string v) : value(v) {
        nodeType = NODE_STRING_CONST;
        exprType = TYPE_STRING;
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Arithmetic Operation Node
class ArithOpNode : public ExpressionNode {
public:
    string op; // PLUS, MINUS, MULT, DIV
    ExpressionNode* left;
    ExpressionNode* right;
    
    ArithOpNode(string operation, ExpressionNode* l, ExpressionNode* r) 
        : op(operation), left(l), right(r) {
        nodeType = NODE_ARITH_OP;
        if(dataTypeToString(l->exprType) == dataTypeToString(r->exprType)) {
            exprType = l->exprType;  // Result type is same as operands if they match
        } else {
            cerr << "Type error" << endl;
        }
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Relational Operation Node
class RelOpNode : public ExpressionNode {
public:
    string op; // LT, LE, GT, GE, EQ, NE
    ExpressionNode* left;
    ExpressionNode* right;
    
    RelOpNode(string operation, ExpressionNode* l, ExpressionNode* r)
        : op(operation), left(l), right(r) {
        nodeType = NODE_REL_OP;
        exprType = TYPE_BOOL;  // Always returns bool
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Logical Operation Node
class LogicalOpNode : public ExpressionNode {
public:
    string op; // AND, OR
    ExpressionNode* left;
    ExpressionNode* right;
    
    LogicalOpNode(string operation, ExpressionNode* l, ExpressionNode* r)
        : op(operation), left(l), right(r) {
        nodeType = NODE_LOGICAL_OP;
        exprType = TYPE_BOOL;  // Always returns bool
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Unary Minus Node
class UnaryMinusNode : public ExpressionNode {
public:
    ExpressionNode* operand;
    
    UnaryMinusNode(ExpressionNode* op) : operand(op) {
        nodeType = NODE_UNARY_MINUS;
        if (dataTypeToString(op->exprType) == "int" || dataTypeToString(op->exprType) == "float") {
            exprType = op->exprType;  // Result type is same as operand if it's int or float
        } else {
            cerr << "Type error: Unary minus can only be applied to int or float" << endl;
        }
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// NOT Node
class NotNode : public ExpressionNode {
public:
    ExpressionNode* operand;
    
    NotNode(ExpressionNode* op) : operand(op) {
        nodeType = NODE_NOT;
        exprType = TYPE_BOOL;  // Always returns bool
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

class TernaryNode : public ExpressionNode {
public:
    ExpressionNode* condition;
    ExpressionNode* trueExpr;
    ExpressionNode* falseExpr;

    TernaryNode(ExpressionNode* cond, ExpressionNode* trueE, ExpressionNode* falseE)
        : condition(cond), trueExpr(trueE), falseExpr(falseE) {
        nodeType = NODE_TERNARY;
        if (trueE->getType() == falseE->getType()) {
            exprType = trueE->getType();  // Result type is same as true/false expression if they match
        } else if ((trueE->getType() == TYPE_INT && falseE->getType() == TYPE_FLOAT) ||
                   (trueE->getType() == TYPE_FLOAT && falseE->getType() == TYPE_INT)) {
            exprType = TYPE_FLOAT;       // Promote to float if one is int and the other is float
        } else {
            exprType = trueE->getType(); // Default to true expression type if they don't match
        }
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;

    ~TernaryNode() {
        delete condition;
        delete trueExpr;
        delete falseExpr;
    }
};

class FunctionCallNode : public ExpressionNode {
public:
    string functionName;
    vector<ExpressionNode*> arguments;

    FunctionCallNode(string name, const vector<ExpressionNode*>& args)
        : functionName(name), arguments(args) {
        nodeType = NODE_FUNC_CALL;
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Statement Node
class StatementNode : public ASTNode {
public:
    virtual ~StatementNode() {}
    virtual bool typeCheck() override = 0;
};

// Read Statement Node
class ReadNode : public StatementNode {
public:
    string variableName;
    DataType dataType;
    
    ReadNode(string var, DataType dt = TYPE_INT) : variableName(var), dataType(dt) {
        nodeType = NODE_READ;
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Write Statement Node
class WriteNode : public StatementNode {
// public:
//     string variableName;
//     bool isStringConstant;
//     string stringValue;
//     DataType dataType;
    
//     WriteNode(string var, DataType dt = TYPE_INT, bool isStr = false, string strVal = "") 
//         : variableName(var), dataType(dt), isStringConstant(isStr), stringValue(strVal) {
//         nodeType = NODE_WRITE;
//     }
    
//     void print(int indent = 0);
//     bool typeCheck() override;
public:
    ExpressionNode* expression;
    
    WriteNode(ExpressionNode* expr) : expression(expr) {
        nodeType = NODE_WRITE;
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Assignment Statement Node
class AssignmentNode : public StatementNode {
public:
    string variableName;
    ExpressionNode* expression;
    DataType dataType;
    
    AssignmentNode(string var, ExpressionNode* expr, DataType dt = TYPE_INT)
        : variableName(var), expression(expr), dataType(dt) {
        nodeType = NODE_ASSIGNMENT;
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

class CallStatementNode : public StatementNode {
public:
    FunctionCallNode* call;

    explicit CallStatementNode(FunctionCallNode* c) : call(c) {
        nodeType = NODE_CALL_STMT;
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

class ReturnNode : public StatementNode {
public:
    ExpressionNode* expression;

    explicit ReturnNode(ExpressionNode* expr = nullptr) : expression(expr) {
        nodeType = NODE_RETURN;
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Sequence Statement Node
class SequenceNode : public StatementNode {
public:
    vector<StatementNode*> statements;
    
    SequenceNode() {
        nodeType = NODE_SEQUENCE;
    }
    
    void addStatement(StatementNode* stmt) {
        statements.push_back(stmt);
    }
    
    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// Parameter info
struct Parameter {
    DataType type;
    string name;
};

// Procedure/Function Node
class ProcedureNode {
public:
    string name;
    DataType returnType;
    vector<Parameter> parameters;
    vector<pair<DataType, string>> localVariables;
    StatementNode* body;
    
    ProcedureNode(string n, DataType rt = TYPE_VOID)
        : name(n), returnType(rt), body(nullptr) {}
    
    void addParameter(DataType type, string name) {
        parameters.push_back({type, name});
    }
    
    void addLocalVariable(DataType type, string name) {
        localVariables.push_back({type, name});
    }
    
    void setBody(StatementNode* b) {
        body = b;
    }
    
    void print();
    bool typeCheck();  // NEW: Type checking
};

// Global variable
struct GlobalVariable {
    DataType type;
    string name;
};

// Program Node (root of AST)
class ProgramNode {
public:
    vector<GlobalVariable> globalVariables;
    vector<ProcedureNode*> procedures;
    
    void addGlobalVariable(DataType type, string name) {
        globalVariables.push_back({type, name});
    }
    
    void addProcedure(ProcedureNode* proc) {
        procedures.push_back(proc);
    }
    
    void print();
    bool typeCheck();  // NEW: Type checking
};

// ─── L4: Control-flow nodes ──────────────────────────────────────────────────

// if (condition) thenStmt
class IfNode : public StatementNode {
public:
    ExpressionNode* condition;
    StatementNode*  thenStmt;

    IfNode(ExpressionNode* cond, StatementNode* then_)
        : condition(cond), thenStmt(then_) {
        nodeType = NODE_IF;
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// if (condition) thenStmt else elseStmt
class IfElseNode : public StatementNode {
public:
    ExpressionNode* condition;
    StatementNode*  thenStmt;
    StatementNode*  elseStmt;

    IfElseNode(ExpressionNode* cond, StatementNode* then_, StatementNode* else_)
        : condition(cond), thenStmt(then_), elseStmt(else_) {
        nodeType = NODE_IF_ELSE;
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// while (condition) body
class WhileNode : public StatementNode {
public:
    ExpressionNode* condition;
    StatementNode*  body;

    WhileNode(ExpressionNode* cond, StatementNode* b)
        : condition(cond), body(b) {
        nodeType = NODE_WHILE;
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

// do body while (condition);
class DoWhileNode : public StatementNode {
public:
    StatementNode*  body;
    ExpressionNode* condition;

    DoWhileNode(StatementNode* b, ExpressionNode* cond)
        : body(b), condition(cond) {
        nodeType = NODE_DO_WHILE;
    }

    void print(int indent = 0) override;
    bool typeCheck() override;
    void accept(ASTVisitor* v) override;
};

#endif // AST_H
