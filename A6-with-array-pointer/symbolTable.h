#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include <string>
#include <map>
#include <vector>
#include <iostream>
#include "ast.h"

using namespace std;

// Symbol information
struct Symbol {
    string name;
    DataType type;
    bool isParameter;
    int lineNumber;
    // L6 extensions
    bool isArray   = false;
    bool isPointer = false;
    vector<int> dims;              // e.g. {4,5} for int a[4][5]; empty for scalars
    DataType elemType = TYPE_INT;  // base element / pointed-to type

    // total element count across all dimensions
    int totalElements() const {
        if (dims.empty()) return 0;
        int n = 1; for (int d : dims) n *= d; return n;
    }

    Symbol(string n, DataType t, bool param = false, int line = 0)
        : name(n), type(t), isParameter(param), lineNumber(line) {}
};

struct ProcedureSignature {
    string name;
    DataType returnType;
    vector<DataType> parameterTypes;
    int lineNumber;
    bool isDefined; // To track if the procedure is defined or just declared

    ProcedureSignature(string n, DataType retType, vector<DataType> paramTypes, int line, bool defined = false) 
        : name(n), returnType(retType), parameterTypes(paramTypes), lineNumber(line), isDefined(defined) {}
};

// Symbol Table with scope support
class SymbolTable {
private:
    map<string, Symbol*> globalSymbols;
    vector<map<string, Symbol*>> scopeStack;
    map<string, ProcedureSignature*> procedures;
public:
    SymbolTable();
    ~SymbolTable();
    
    // Scope management
    void enterScope();
    void exitScope();
    
    // Symbol management
    bool declareSymbol(string name, DataType type, bool isParameter = false, int line = 0);
    bool declareArray(string name, DataType elemType, const vector<int>& dims, int line = 0);
    bool declarePointer(string name, DataType baseType, int line = 0);
    Symbol* lookupSymbol(string name);
    DataType getSymbolType(string name);
    bool symbolExists(string name);
    bool isGlobalScope();
    
    bool declareProcedure(string name, DataType returnType, vector<DataType> parameterTypes, int line);
    bool defineProcedure(string name, DataType returnType, vector<DataType> parameterTypes, int line);
    ProcedureSignature* lookupProcedure(const string& name);
    // Clear all symbols
    void clear();
    
    // Debug
    void printSymbols();
};

// Type checking helper functions
class TypeChecker {
public:
    static bool isNumericType(DataType type);
    static bool isCompatible(DataType type1, DataType type2);
    static string typeToString(DataType type);
};

// Global symbol table instance
extern SymbolTable* globalSymbolTable;

#endif // SYMBOL_TABLE_H
