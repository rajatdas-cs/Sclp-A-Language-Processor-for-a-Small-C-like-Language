#include "ast.h"
#include "tac.h"
#include "symbolTable.h"
#include <algorithm>
#include <iostream>
#include <iomanip>

using namespace std;

string dataTypeToString(DataType type) {
    switch(type) {
        case TYPE_INT: return "int";
        case TYPE_FLOAT: return "float";
        case TYPE_BOOL: return "bool";
        case TYPE_STRING: return "string";
        case TYPE_VOID: return "void";
        default: return "unknown";
    }
}

string procedureLabel(const string& name) {
    return name == "main" ? name : name + "_";
}

int dataTypeSize(DataType type) {
    return type == TYPE_FLOAT ? 8 : 4;
}

static DataType activeReturnType = TYPE_VOID;

void ASTNode::printIndent(int indent) {
    for(int i = 0; i < indent; i++) {
        cout << "   ";
    }
}

// NameNode implementation
void NameNode::print(int indent) {
    printIndent(indent);
    cout << "Name : " << name << " <" << dataTypeToString(dataType) << ">" << endl;
}

// NumberNode implementation
void NumberNode::print(int indent) {
    printIndent(indent);
    cout << "Num : " << value << endl;
}

// FloatNode implementation
void FloatNode::print(int indent) {
    printIndent(indent);
    cout << "Num : " << fixed << setprecision(2) << value << endl;
}

// StringNode implementation
void StringNode::print(int indent) {
    printIndent(indent);
    cout << "String : " << value << endl;
}

void FunctionCallNode::print(int indent) {
    printIndent(indent);
    cout << "Call: " << procedureLabel(functionName) << endl;
}

// ArithOpNode implementation
void ArithOpNode::print(int indent) {
    printIndent(indent);
    cout << "Arith: " << op << "<int>" << endl;
    
    printIndent(indent + 1);
    if (left->nodeType == NODE_NAME) {
        NameNode* nameLeft = (NameNode*)left;
        cout << "L_Opd (Name : " << nameLeft->name << " <" 
             << dataTypeToString(nameLeft->dataType) << ">)" << endl;
    } else if (left->nodeType == NODE_NUMBER) {
        NumberNode* numLeft = (NumberNode*)left;
        cout << "L_Opd (Num : " << numLeft->value << ")" << endl;
    } else {
        cout << "L_Opd (" << endl;
        left->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    }
    
    printIndent(indent + 1);
    if (right->nodeType == NODE_NAME) {
        NameNode* nameRight = (NameNode*)right;
        cout << "R_Opd (Name : " << nameRight->name << " <" 
             << dataTypeToString(nameRight->dataType) << ">))" << endl;
    } else if (right->nodeType == NODE_NUMBER) {
        NumberNode* numRight = (NumberNode*)right;
        cout << "R_Opd (Num : " << numRight->value << "))" << endl;
    } else if (right->nodeType == NODE_ARITH_OP) {
        cout << "R_Opd (" << endl;
        right->print(indent + 2);
        printIndent(indent + 1);
        cout << "))" << endl;
    } else {
        cout << "R_Opd (" << endl;
        right->print(indent + 2);
        printIndent(indent + 1);
        cout << "))" << endl;
    }
}

// RelOpNode implementation
void RelOpNode::print(int indent) {
    printIndent(indent);
    cout << "Condition: " << op << "<bool>" << endl;
    
    printIndent(indent + 1);
    cout << "L_Opd (" << endl;
    
    // Print left operand
    if (left->nodeType == NODE_ARITH_OP) {
        left->print(indent + 2);
    } else if (left->nodeType == NODE_NAME) {
        NameNode* nameLeft = (NameNode*)left;
        printIndent(indent + 2);
        cout << "Name : " << nameLeft->name << " <" 
             << dataTypeToString(nameLeft->dataType) << ">" << endl;
    } 
    else if (left->nodeType == NODE_UNARY_MINUS) {
        UnaryMinusNode* unaryLeft = (UnaryMinusNode*)left;
        unaryLeft->print(indent + 2);
    }
    else if (left->nodeType == NODE_NUMBER) {
        left->print(indent + 2);
    }
    
    printIndent(indent + 1);
    cout << ")" << endl;
    
    printIndent(indent + 1);
    cout << "R_Opd (" << endl;
    
    // Print right operand
    if (right->nodeType == NODE_ARITH_OP) {
        right->print(indent + 2);
    } else if (right->nodeType == NODE_NAME) {
        NameNode* nameRight = (NameNode*)right;
        printIndent(indent + 2);
        cout << "Name : " << nameRight->name << " <" 
             << dataTypeToString(nameRight->dataType) << ">" << endl;
    } 
    else if (right->nodeType == NODE_UNARY_MINUS) {
        UnaryMinusNode* unaryRight = (UnaryMinusNode*)right;
        unaryRight->print(indent + 2);
    }
    else if (right->nodeType == NODE_NUMBER) {
        right->print(indent + 2);
    }
    else if (right->nodeType == NODE_FLOAT_NUM) {
        right->print(indent + 2);
    }
    
    printIndent(indent + 1);
    cout << "))" << endl;
}

// LogicalOpNode implementation
void LogicalOpNode::print(int indent) {
    printIndent(indent);
    cout << "Condition: " << op << "<bool>" << endl;
    
    printIndent(indent + 1);
    cout << "L_Opd (" << endl;
    if (left->nodeType == NODE_REL_OP || left->nodeType == NODE_LOGICAL_OP) {
        left->print(indent + 2);
    } 
    else if (left->nodeType == NODE_NOT){
        left->print(indent + 2);
    }
    else if (left->nodeType == NODE_NAME) {
        NameNode* nameLeft = (NameNode*)left;
        printIndent(indent + 2);
        cout << "Name : " << nameLeft->name << " <" 
             << dataTypeToString(nameLeft->dataType) << ">" << endl;
    }
    printIndent(indent + 1);
    cout << ")" << endl;
    
    printIndent(indent + 1);
    cout << "R_Opd (" << endl;
    if (right->nodeType == NODE_REL_OP || right->nodeType == NODE_LOGICAL_OP) {
        right->print(indent + 2);
    }
    else if (right->nodeType == NODE_NOT){
        right->print(indent + 2);
    }
    else if (right->nodeType == NODE_NAME) {
        NameNode* nameRight = (NameNode*)right;
        printIndent(indent + 2);
        cout << "Name : " << nameRight->name << " <" 
             << dataTypeToString(nameRight->dataType) << ">" << endl;
    }
    printIndent(indent + 1);
    cout << "))" << endl;
}

// UnaryMinusNode implementation
void UnaryMinusNode::print(int indent) {
    printIndent(indent);
    cout << "UnaryMinus:" << endl;
    operand->print(indent + 1);
}

// NotNode implementation
void NotNode::print(int indent) {
    printIndent(indent);
    cout << "NOT:" << endl;
    operand->print(indent + 1);
}

// ReadNode implementation
void ReadNode::print(int indent) {
    printIndent(indent);
    cout << "Read: Name : " << variableName << " <" 
         << dataTypeToString(dataType) << ">" << endl;
}

// WriteNode implementation
void WriteNode::print(int indent) {
    printIndent(indent);
    if(expression->nodeType == NODE_STRING_CONST){
        StringNode* strNode = (StringNode*)expression;
        cout << "Write: String Constant : \"" << strNode->value << "\"" << endl;
    }
    else if(expression->nodeType == NODE_NAME) {
        NameNode* nameExpr = (NameNode*)expression;
        cout << "Write: Name : " << nameExpr->name << " <" 
             << dataTypeToString(nameExpr->dataType) << ">" << endl;
    }
    else if(expression->nodeType == NODE_NUMBER) {
        NumberNode* numExpr = (NumberNode*)expression;
        cout << "Write: Num : " << numExpr->value << endl;
    }
     else if(expression->nodeType == NODE_FLOAT_NUM) {
        FloatNode* floatExpr = (FloatNode*)expression;
        cout << "Write: Num : " << fixed << setprecision(2) << floatExpr->value << endl;
    }
    else if (expression->nodeType == NODE_UNARY_MINUS) {
        UnaryMinusNode* unaryExpr = (UnaryMinusNode*)expression;
        cout << "Write: Unary Minus Expression" << endl;
        unaryExpr->print(indent + 1);
    }
    else {
        expression->print(indent + 1);
    }
}

// AssignmentNode implementation
void AssignmentNode::print(int indent) {
    printIndent(indent);
    cout << "Asgn:" << endl;
    
    printIndent(indent + 1);
    cout << "LHS (Name : " << variableName << " <" 
         << dataTypeToString(dataType) << ">)" << endl;
    
    printIndent(indent + 1);
    cout << "RHS (" << endl;
    
    if (expression->nodeType == NODE_ARITH_OP) {
        ArithOpNode* arithExpr = (ArithOpNode*)expression;
        arithExpr->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    } 
    else if (expression->nodeType == NODE_UNARY_MINUS) {
        UnaryMinusNode* unaryExpr = (UnaryMinusNode*)expression;
        unaryExpr->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    }
    else if(expression->nodeType == NODE_TERNARY) {
        TernaryNode* ternaryExpr = (TernaryNode*)expression;
        ternaryExpr->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    }
    else if (expression->nodeType == NODE_REL_OP) {
        RelOpNode* relExpr = (RelOpNode*)expression;
        relExpr->print(indent + 2);
        cout << ")";
        // For boolean assignments, add True_Part and False_Part
        //printIndent(indent + 2);
        //cout << "True_Part (Name : num1 <int>)" << endl;
        //printIndent(indent + 2);
        //cout << "False_Part (Name : num2 <int>))" << endl;
    } else if (expression->nodeType == NODE_LOGICAL_OP) {
        LogicalOpNode* logExpr = (LogicalOpNode*)expression;
        logExpr->print(indent + 2);
        cout << ")";
        // For boolean assignments, add True_Part and False_Part
        //printIndent(indent + 2);
        //cout << "True_Part (Name : num1 <int>)" << endl;
        //printIndent(indent + 2);
        //cout << "False_Part (Name : num2 <int>))" << endl;
    } else if (expression->nodeType == NODE_NAME) {
        NameNode* nameExpr = (NameNode*)expression;
        nameExpr->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    } else if (expression->nodeType == NODE_NUMBER) {
        NumberNode* numExpr = (NumberNode*)expression;
        numExpr->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    }
    else if(expression->nodeType == NODE_FLOAT_NUM) {
        FloatNode* floatExpr = (FloatNode*)expression;
        floatExpr->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    }
     else if (expression->nodeType == NODE_STRING_CONST) {
        StringNode* strExpr = (StringNode*)expression;
        strExpr->print(indent + 2);
        printIndent(indent + 1);
        cout << ")" << endl;
    }
}

void CallStatementNode::print(int indent) {
    printIndent(indent);
    cout << "CallStmt:" << endl;
    if (call) call->print(indent + 1);
}

void ReturnNode::print(int indent) {
    printIndent(indent);
    cout << "Return:" << endl;
    if (expression) expression->print(indent + 1);
}

// SequenceNode implementation
void SequenceNode::print(int indent) {
    for (size_t i = 0; i < statements.size(); i++) {
        statements[i]->print(indent);
    }
}

// ProcedureNode implementation
void ProcedureNode::print() {
    cout << "**PROCEDURE: " << name << endl;
    cout << "   Return Type: <" << dataTypeToString(returnType) << ">" << endl;
    
    // Print formal parameters
    cout << "   Formal Parameters:" << endl;
    if (parameters.empty()) {
       // cout << "      (none)" << endl;
    } else {
        for (const auto& param : parameters) {
            cout << "      " << dataTypeToString(param.type) << " " << param.name << endl;
        }
    }
    
    // Print local variables
    // if (!localVariables.empty()) {
    //     cout << "   Local Variables:" << endl;
    //     for (const auto& var : localVariables) {
    //         cout << "      " << dataTypeToString(var.first) << " " << var.second << endl;
    //     }
    // }
    
    // Print AST
    cout << "**BEGIN: Abstract Syntax Tree" << endl;
    if (body) {
        body->print(1);
    }
    cout << "**END: Abstract Syntax Tree" << endl;
}

// ProgramNode implementation
void ProgramNode::print() {
    // Print global variables if any
    // if (!globalVariables.empty()) {
    //     cout << "Global Variables:" << endl;
    //     for (const auto& gvar : globalVariables) {
    //         cout << "   " << dataTypeToString(gvar.type) << " " << gvar.name << endl;
    //     }
    //     cout << endl;
    // }
    
    // Print all procedures
    for (auto proc : procedures) {
        proc->print();
        //cout << endl;
    }
}

void TernaryNode::print(int indent) {
    if(condition->nodeType == NODE_REL_OP || condition->nodeType == NODE_LOGICAL_OP) {
        condition->print(indent+2);
    }
    else if (condition->nodeType == NODE_NAME) {
        NameNode* nameCond = (NameNode*)condition;
        printIndent(indent + 2);
        cout << "Condition (Name : " << nameCond->name << " <" 
             << dataTypeToString(nameCond->dataType) << ">)" << endl;
    }
    else if (condition->nodeType == NODE_UNARY_MINUS) {
        condition->print(indent+2);
    }
    else if (condition->nodeType == NODE_NUMBER) {
        condition->print(indent+2);
    }
    else{
        condition->print(indent+2);
    }

    printIndent(indent + 1);
    cout << "True_Part (" << endl;
    if(trueExpr->nodeType == NODE_ARITH_OP) {
        trueExpr->print(indent + 2);
    }
    else if (trueExpr->nodeType == NODE_NAME) {
        NameNode* nameTrue = (NameNode*)trueExpr;
        printIndent(indent + 2);
        cout << "Name : " << nameTrue->name << " <" 
             << dataTypeToString(nameTrue->dataType) << ">" << endl;
    }
    else if (trueExpr->nodeType == NODE_NUMBER) {
        trueExpr->print(indent + 2);
    }
    else if(trueExpr->nodeType == NODE_FLOAT_NUM) {
        trueExpr->print(indent + 2);
    }
    else{
        trueExpr->print(indent + 2);
    }   
    printIndent(indent + 1);
    cout << ")" << endl;
    printIndent(indent + 1);
    cout << "False_Part (" << endl;
    if(falseExpr->nodeType == NODE_ARITH_OP) {
        falseExpr->print(indent + 2);   
    }
    else if (falseExpr->nodeType == NODE_NAME) {
        NameNode* nameFalse = (NameNode*)falseExpr;
        printIndent(indent + 2);
        cout << "Name : " << nameFalse->name << " <" 
             << dataTypeToString(nameFalse->dataType) << ">" << endl;
    }
    else if (falseExpr->nodeType == NODE_NUMBER) {
        falseExpr->print(indent + 2);
    }
    else if(falseExpr->nodeType == NODE_FLOAT_NUM) {
        falseExpr->print(indent + 2);
    }
    else{
        falseExpr->print(indent + 2);
    }
    printIndent(indent + 1);
    cout << ")" << endl;
}

// ========== TYPE CHECKING IMPLEMENTATIONS ==========

// NameNode type checking
bool NameNode::typeCheck() {
    // Variables are already typed from symbol table
    if (dataType == TYPE_VOID) {
        cerr << "Type Error: Undeclared variable '" << name << "'" << endl;
        return false;
    }
    return true;
}

// NumberNode type checking
bool NumberNode::typeCheck() {
    // Literals are always valid
    return true;
}

// FloatNode type checking
bool FloatNode::typeCheck() {
    // Literals are always valid
    return true;
}

// StringNode type checking
bool StringNode::typeCheck() {
    // Literals are always valid
    return true;
}

bool FunctionCallNode::typeCheck() {
    bool valid = true;
    ProcedureSignature* proc = globalSymbolTable->lookupProcedure(functionName);

    for (ExpressionNode* arg : arguments) {
        if (arg && !arg->typeCheck()) valid = false;
    }

    if (!proc) {
        cerr << "Type Error: call to undeclared procedure '" << functionName << "'" << endl;
        return false;
    }

    if (proc->parameterTypes.size() != arguments.size()) {
        cerr << "Type Error: procedure '" << functionName << "' expects "
             << proc->parameterTypes.size() << " arguments, got "
             << arguments.size() << endl;
        valid = false;
    }

    size_t limit = min(proc->parameterTypes.size(), arguments.size());
    for (size_t i = 0; i < limit; ++i) {
        if (!TypeChecker::isCompatible(proc->parameterTypes[i], arguments[i]->getType())) {
            valid = false;
        }
    }

    exprType = proc->returnType;
    return valid;
}

// ArithOpNode type checking
bool ArithOpNode::typeCheck() {
    bool valid = true;
    
    // Check children first
    if (!left->typeCheck()) valid = false;
    if (!right->typeCheck()) valid = false;
    
    if (!TypeChecker::isCompatible(left->getType(), right->getType())) {
        valid = false;
    }
    
    // Check operand types must be numeric
    // if (!TypeChecker::isNumericType(left->getType())) {
    //     cerr << "Type Error: Left operand of arithmetic '" << op 
    //          << "' must be numeric, got " << dataTypeToString(left->getType()) << endl;
    //     valid = false;
    // }
    
    // if (!TypeChecker::isNumericType(right->getType())) {
    //     cerr << "Type Error: Right operand of arithmetic '" << op 
    //          << "' must be numeric, got " << dataTypeToString(right->getType()) << endl;
    //     valid = false;
    // }
    
    // // Update result type: float if either is float, else int
    // if (left->getType() == TYPE_FLOAT || right->getType() == TYPE_FLOAT) {
    //     exprType = TYPE_FLOAT;
    // } else {
    //     exprType = TYPE_INT;
    // }
    
    return valid;
}

// RelOpNode type checking
bool RelOpNode::typeCheck() {
    bool valid = true;
    
    // Check children first
    if (!left->typeCheck()) valid = false;
    if (!right->typeCheck()) valid = false;
    
    // Operands must be numeric — bool and string are not ordered types
    if (!TypeChecker::isNumericType(left->getType())) {
        cerr << "Type Error: left operand of relational operator '"
             << op << "' must be int or float, got "
             << dataTypeToString(left->getType()) << endl;
        valid = false;
    }
    if (!TypeChecker::isNumericType(right->getType())) {
        cerr << "Type Error: right operand of relational operator '"
             << op << "' must be int or float, got "
             << dataTypeToString(right->getType()) << endl;
        valid = false;
    }
    
    // Check type compatibility
    if (!TypeChecker::isCompatible(left->getType(), right->getType())) {
        valid = false;
    }
    
    // Result is always bool
    exprType = TYPE_BOOL;
    
    return valid;
}

// LogicalOpNode type checking
bool LogicalOpNode::typeCheck() {
    bool valid = true;
    
    // Check children first
    if (!left->typeCheck()) valid = false;
    if (!right->typeCheck()) valid = false;
    
    // Check operands must be bool
    if (left->getType() != TYPE_BOOL) {
        valid = false;
    }
    
    if (right->getType() != TYPE_BOOL) {
        valid = false;
    }
    
    // Result is always bool
    exprType = TYPE_BOOL;
    
    return valid;
}

// UnaryMinusNode type checking
bool UnaryMinusNode::typeCheck() {
    bool valid = operand->typeCheck();
    
    // Check operand must be numeric
    if (!TypeChecker::isNumericType(operand->getType())) {
        valid = false;
    }
    
    // Result type is same as operand
    exprType = operand->getType();
    
    return valid;
}

// NotNode type checking
bool NotNode::typeCheck() {
    bool valid = operand->typeCheck();
    
    // Check operand must be bool
    if (operand->getType() != TYPE_BOOL) {
        valid = false;
    }
    
    // Result is always bool
    exprType = TYPE_BOOL;
    
    return valid;
}

bool TernaryNode::typeCheck() {
    bool valid = true;
    
    // Check condition
    if (!condition->typeCheck()) valid = false;

    // Condition must evaluate to bool
    if (condition->getType() != TYPE_BOOL) {
        cerr << "Type Error: ternary condition must be of type bool, got "
             << dataTypeToString(condition->getType()) << endl;
        valid = false;
    }

    // Check true and false expressions
    if (!trueExpr->typeCheck()) valid = false;
    if (!falseExpr->typeCheck()) valid = false;
    
    // True and False parts must be compatible
    if (!TypeChecker::isCompatible(trueExpr->getType(), falseExpr->getType())) {
        valid = false;
    }
    
    if (trueExpr->getType() == TYPE_FLOAT || falseExpr->getType() == TYPE_FLOAT) {
        exprType = TYPE_FLOAT;
    } else if  (trueExpr->getType() == falseExpr->getType()) {
        exprType = trueExpr->getType(); // or falseExpr->getType(), they
    }
    else {
        exprType = trueExpr->getType(); // Default to trueExpr's type if compatible but different (e.g. int vs float)
    }
    
    return valid;
}
// ReadNode type checking
bool ReadNode::typeCheck() {
    if (dataType == TYPE_BOOL || dataType == TYPE_STRING) {
        return false;
    }
    return true;
}

// WriteNode type checking
bool WriteNode::typeCheck() {
    bool valid = expression->typeCheck();
    if (expression->getType() == TYPE_BOOL) {
        return false;
    }
    return valid;
}

// AssignmentNode type checking
bool AssignmentNode::typeCheck() {
    bool valid = expression->typeCheck();
    
    // Check assignment compatibility
    if (!TypeChecker::isCompatible(dataType, expression->getType())) {
        valid = false;
    }
    
    return valid;
}

bool CallStatementNode::typeCheck() {
    return call ? call->typeCheck() : true;
}

bool ReturnNode::typeCheck() {
    if (activeReturnType == TYPE_VOID) {
        return expression == nullptr;
    }

    if (!expression) return false;
    if (!expression->typeCheck()) return false;
    return TypeChecker::isCompatible(activeReturnType, expression->getType());
}

// SequenceNode type checking
bool SequenceNode::typeCheck() {
    bool valid = true;
    
    for (auto stmt : statements) {
        if (!stmt->typeCheck()) {
            valid = false;
        }
    }
    
    return valid;
}

// ProcedureNode type checking
bool ProcedureNode::typeCheck() {
    DataType saved = activeReturnType;
    activeReturnType = returnType;
    if (body) {
        bool valid = body->typeCheck();
        activeReturnType = saved;
        return valid;
    }
    activeReturnType = saved;
    return true;
}

// ProgramNode type checking
bool ProgramNode::typeCheck() {
    bool valid = true;
    
    //cout << "\n========== TYPE CHECKING ==========\n" << endl;
    
    for (auto proc : procedures) {
        if (!proc->typeCheck()) {
            valid = false;
        }
    }
    
    if (valid) {
        //cout << "\n Type checking PASSED! No type errors found.\n" << endl;
    } else {
        //cout << "\n Type checking FAILED! See errors above.\n" << endl;
    }
    
    //cout << "===================================\n" << endl;
    
    return valid;
}

// ─── accept() implementations (visitor double-dispatch) ──────────────────────

void NameNode::accept(ASTVisitor* v)       { v->visit(this); }
void NumberNode::accept(ASTVisitor* v)     { v->visit(this); }
void FloatNode::accept(ASTVisitor* v)      { v->visit(this); }
void StringNode::accept(ASTVisitor* v)     { v->visit(this); }
void FunctionCallNode::accept(ASTVisitor* v){ v->visit(this); }
void ArithOpNode::accept(ASTVisitor* v)    { v->visit(this); }
void RelOpNode::accept(ASTVisitor* v)      { v->visit(this); }
void LogicalOpNode::accept(ASTVisitor* v)  { v->visit(this); }
void UnaryMinusNode::accept(ASTVisitor* v) { v->visit(this); }
void NotNode::accept(ASTVisitor* v)        { v->visit(this); }
void TernaryNode::accept(ASTVisitor* v)    { v->visit(this); }
void ReadNode::accept(ASTVisitor* v)       { v->visit(this); }
void WriteNode::accept(ASTVisitor* v)      { v->visit(this); }
void AssignmentNode::accept(ASTVisitor* v) { v->visit(this); }
void CallStatementNode::accept(ASTVisitor* v){ v->visit(this); }
void ReturnNode::accept(ASTVisitor* v)     { v->visit(this); }
void SequenceNode::accept(ASTVisitor* v)   { v->visit(this); }
// L6
void ArrayAccessNode::accept(ASTVisitor* v) { v->visit(this); }
void AddrOfNode::accept(ASTVisitor* v)      { v->visit(this); }
void DerefNode::accept(ASTVisitor* v)       { v->visit(this); }
void ArrayAssignNode::accept(ASTVisitor* v) { v->visit(this); }
void DerefAssignNode::accept(ASTVisitor* v) { v->visit(this); }

// ─── L4 node implementations ──────────────────────────────────────────────────

// IfNode
void IfNode::print(int indent) {
    printIndent(indent);
    cout << "If:" << endl;
    printIndent(indent + 1);
    cout << "Condition:" << endl;
    condition->print(indent + 2);
    printIndent(indent + 1);
    cout << "Then:" << endl;
    thenStmt->print(indent + 2);
}

bool IfNode::typeCheck() {
    bool valid = condition->typeCheck();
    if (condition->getType() != TYPE_BOOL) {
        cerr << "Type Error: if condition must be bool, got "
             << dataTypeToString(condition->getType()) << endl;
        valid = false;
    }
    if (!thenStmt->typeCheck()) valid = false;
    return valid;
}

void IfNode::accept(ASTVisitor* v) { v->visit(this); }

// IfElseNode
void IfElseNode::print(int indent) {
    printIndent(indent);
    cout << "If-Else:" << endl;
    printIndent(indent + 1);
    cout << "Condition:" << endl;
    condition->print(indent + 2);
    printIndent(indent + 1);
    cout << "Then:" << endl;
    thenStmt->print(indent + 2);
    printIndent(indent + 1);
    cout << "Else:" << endl;
    elseStmt->print(indent + 2);
}

bool IfElseNode::typeCheck() {
    bool valid = condition->typeCheck();
    if (condition->getType() != TYPE_BOOL) {
        cerr << "Type Error: if condition must be bool, got "
             << dataTypeToString(condition->getType()) << endl;
        valid = false;
    }
    if (!thenStmt->typeCheck()) valid = false;
    if (!elseStmt->typeCheck()) valid = false;
    return valid;
}

void IfElseNode::accept(ASTVisitor* v) { v->visit(this); }

// WhileNode
void WhileNode::print(int indent) {
    printIndent(indent);
    cout << "While:" << endl;
    printIndent(indent + 1);
    cout << "Condition:" << endl;
    condition->print(indent + 2);
    printIndent(indent + 1);
    cout << "Body:" << endl;
    body->print(indent + 2);
}

bool WhileNode::typeCheck() {
    bool valid = condition->typeCheck();
    if (condition->getType() != TYPE_BOOL) {
        cerr << "Type Error: while condition must be bool, got "
             << dataTypeToString(condition->getType()) << endl;
        valid = false;
    }
    if (!body->typeCheck()) valid = false;
    return valid;
}

void WhileNode::accept(ASTVisitor* v) { v->visit(this); }

// DoWhileNode
void DoWhileNode::print(int indent) {
    printIndent(indent);
    cout << "Do-While:" << endl;
    printIndent(indent + 1);
    cout << "Body:" << endl;
    body->print(indent + 2);
    printIndent(indent + 1);
    cout << "Condition:" << endl;
    condition->print(indent + 2);
}

bool DoWhileNode::typeCheck() {
    bool valid = body->typeCheck();
    if (!condition->typeCheck()) valid = false;
    if (condition->getType() != TYPE_BOOL) {
        cerr << "Type Error: do-while condition must be bool, got "
             << dataTypeToString(condition->getType()) << endl;
        valid = false;
    }
    return valid;
}

void DoWhileNode::accept(ASTVisitor* v) { v->visit(this); }

// ─── L6: Array / Pointer implementations ─────────────────────────────────────

void ReadArrayNode::print(int indent) {
    printIndent(indent);
    cout << "ReadArray: " << arrayName << "[..]" << endl;
    for (auto* idx : indices) idx->print(indent + 1);
}
bool ReadArrayNode::typeCheck() {
    for (auto* idx : indices) if (!idx->typeCheck()) return false;
    return true;
}
void ReadArrayNode::accept(ASTVisitor* v) { v->visit(this); }

void ArrayAccessNode::print(int indent) {
    printIndent(indent);
    cout << "ArrayAccess: " << arrayName << " <" << dataTypeToString(elemType) << ">" << endl;
    for (auto* idx : indices) idx->print(indent + 1);
}
bool ArrayAccessNode::typeCheck() {
    for (auto* idx : indices) if (!idx->typeCheck()) return false;
    return true;
}

void AddrOfNode::print(int indent) {
    printIndent(indent);
    cout << "AddrOf: &" << varName << endl;
}
bool AddrOfNode::typeCheck() { return true; }

void DerefNode::print(int indent) {
    printIndent(indent);
    cout << "Deref: *<" << dataTypeToString(exprType) << ">" << endl;
    ptr->print(indent + 1);
}
bool DerefNode::typeCheck() { return ptr->typeCheck(); }

void ArrayAssignNode::print(int indent) {
    printIndent(indent);
    cout << "ArrayAssign: " << arrayName << "[..] =" << endl;
    for (auto* idx : indices) idx->print(indent + 1);
    value->print(indent + 1);
}
bool ArrayAssignNode::typeCheck() {
    for (auto* idx : indices) if (!idx->typeCheck()) return false;
    bool ok = value->typeCheck();
    if (!TypeChecker::isCompatible(elemType, value->getType())) ok = false;
    return ok;
}

void DerefAssignNode::print(int indent) {
    printIndent(indent);
    cout << "DerefAssign: *ptr = " << endl;
    ptr->print(indent + 1);
    value->print(indent + 1);
}
bool DerefAssignNode::typeCheck() { return ptr->typeCheck() && value->typeCheck(); }
