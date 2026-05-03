#include "symbolTable.h"
#include "ast.h"
#include <iostream>

using namespace std;

// Global symbol table instance
SymbolTable* globalSymbolTable = new SymbolTable();

// ========== SymbolTable Implementation ==========

SymbolTable::SymbolTable() {
    // Constructor
}

SymbolTable::~SymbolTable() {
    clear();
}

void SymbolTable::enterScope() {
    // Push a new local scope
    scopeStack.push_back(map<string, Symbol*>());
}

void SymbolTable::exitScope() {
    // Pop the current scope and free symbols
    if (!scopeStack.empty()) {
        auto& scope = scopeStack.back();
        for (auto& pair : scope) {
            delete pair.second;
        }
        scopeStack.pop_back();
    }
}

bool SymbolTable::declareSymbol(string name, DataType type, bool isParameter, int line) {
    Symbol* sym = new Symbol(name, type, isParameter, line);
    if (procedures.find(name) != procedures.end()) {
        cerr << "Error at line " << line << ": '" << name << "' is already declared as a procedure" << endl;
        delete sym;
        return false;
    }
    if (isGlobalScope()) {
        // Declare in global scope
        if (globalSymbols.find(name) != globalSymbols.end()) {
            //cerr << "Error at line " << line << ": Redeclaration of global variable '" << name << "'" << endl;
            delete sym;
            return false;
        }
        globalSymbols[name] = sym;
    } else {
        // Declare in current local scope
        auto& currentScope = scopeStack.back();
        if (currentScope.find(name) != currentScope.end()) {
            //cerr << "Error at line " << line << ": Redeclaration of variable '" << name << "' in current scope" << endl;
            delete sym;
            return false;
        }
        currentScope[name] = sym;
    }
    return true;
}

bool SymbolTable::declareArray(string name, DataType elemType, const vector<int>& dims, int line) {
    if (!declareSymbol(name, TYPE_INT, false, line)) return false;
    Symbol* sym = lookupSymbol(name);
    sym->isArray  = true;
    sym->dims     = dims;
    sym->elemType = elemType;
    return true;
}

bool SymbolTable::declarePointer(string name, DataType baseType, int line) {
    if (!declareSymbol(name, TYPE_INT, false, line)) return false;
    Symbol* sym = lookupSymbol(name);
    sym->isPointer = true;
    sym->elemType  = baseType;
    return true;
}

bool SymbolTable::declareProcedure(string name, DataType returnType, vector<DataType> paramTypes, int line) {
    if (globalSymbols.find(name) != globalSymbols.end()) {
        cerr << "Error at line " << line << ": '" << name << "' is already declared as a global variable" << endl;
        return false;
    }
    if(procedures.find(name) != procedures.end()) {
        ProcedureSignature* existing = procedures[name];
        if(existing->isDefined){
            return false;
        }
        if(existing->returnType != returnType) {
            return false;
        }
        if(existing->parameterTypes.size() != paramTypes.size()) {
            return false;
        }
        for(size_t i = 0; i < paramTypes.size(); i++) {
            if(existing->parameterTypes[i] != paramTypes[i]) {
                return false;
            }
        }
    }
    procedures[name] = new ProcedureSignature(name, returnType, paramTypes, line, false);
    return true;
}

bool SymbolTable::defineProcedure(string name, DataType returnType, vector<DataType> paramTypes, int line) {
    if (globalSymbols.find(name) != globalSymbols.end()) {
        cerr << "Error at line " << line << ": '" << name << "' is already declared as a global variable" << endl;
        return false;
    }
    auto it = procedures.find(name);
    if (it != procedures.end()) {
        ProcedureSignature* existing = it->second;
        if (existing->isDefined) return false;
        if (existing->returnType != returnType) return false;
        if (existing->parameterTypes.size() != paramTypes.size()) return false;
        for (size_t i = 0; i < paramTypes.size(); i++) {
            if (existing->parameterTypes[i] != paramTypes[i]) return false;
        }
        existing->isDefined = true;
        return true;
    }

    procedures[name] = new ProcedureSignature(name, returnType, paramTypes, line, true);
    return true;
}

ProcedureSignature* SymbolTable::lookupProcedure(const string& name) {
    auto it = procedures.find(name);
    return it == procedures.end() ? nullptr : it->second;
}

Symbol* SymbolTable::lookupSymbol(string name) {
    // Search local scopes from innermost to outermost
    for (int i = scopeStack.size() - 1; i >= 0; i--) {
        auto it = scopeStack[i].find(name);
        if (it != scopeStack[i].end()) {
            return it->second;
        }
    }
    
    // Search global scope
    auto it = globalSymbols.find(name);
    if (it != globalSymbols.end()) {
        return it->second;
    }
    
    return nullptr;
}

DataType SymbolTable::getSymbolType(string name) {
    Symbol* sym = lookupSymbol(name);
    if (sym) {
        return sym->type;
    }
    //cerr << "Warning: Undeclared variable '" << name << "', assuming int" << endl;
    return TYPE_VOID; // Default to int to continue parsing
}

bool SymbolTable::symbolExists(string name) {
    return lookupSymbol(name) != nullptr;
}

bool SymbolTable::isGlobalScope() {
    return scopeStack.empty();
}

void SymbolTable::clear() {
    // Clear global symbols
    for (auto& pair : globalSymbols) {
        delete pair.second;
    }
    globalSymbols.clear();
    
    // Clear all scopes
    while (!scopeStack.empty()) {
        exitScope();
    }

    for (auto& pair : procedures) {
        delete pair.second;
    }
    procedures.clear();
}

void SymbolTable::printSymbols() {
    //cout << "=== Symbol Table ===" << endl;
    
    if (!globalSymbols.empty()) {
        cout << "Global Scope:" << endl;
        for (auto& pair : globalSymbols) {
            cout << "  " << pair.first << " : " << dataTypeToString(pair.second->type) << endl;
        }
    }
    
    for (size_t i = 0; i < scopeStack.size(); i++) {
        cout << "Local Scope " << i << ":" << endl;
        for (auto& pair : scopeStack[i]) {
            cout << "  " << pair.first << " : " << dataTypeToString(pair.second->type);
            if (pair.second->isParameter) {
                cout << " (parameter)";
            }
            cout << endl;
        }
    }
    //cout << "====================" << endl;
}

// ========== TypeChecker Implementation ==========

bool TypeChecker::isNumericType(DataType type) {
    return type == TYPE_INT || type == TYPE_FLOAT;
}

bool TypeChecker::isCompatible(DataType type1, DataType type2) {
    // Same types are compatible
    if (type1 == type2) return true;
    
    // Numeric types are compatible with each other
    //if (isNumericType(type1) && isNumericType(type2)) return true;
    
    return false;
}

string TypeChecker::typeToString(DataType type) {
    return dataTypeToString(type);
}
