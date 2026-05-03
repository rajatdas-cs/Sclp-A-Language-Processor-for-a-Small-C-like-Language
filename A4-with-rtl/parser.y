%{
    #include "ast.h"
    #include "symbolTable.h"
    #include <iostream>
    #include <string>
    #include <vector>
    #include <fstream>
    #include <cstdlib>


    using namespace std;

    extern int yylineno;
    int yylex(void);
    void yyerror(string msg);

    extern bool semantic_error_flag;

    ProgramNode* programRoot = new ProgramNode();
    ProcedureNode* currentProcedure = nullptr;
    DataType currentReturnType = TYPE_VOID;
    DataType currentVariableType = TYPE_VOID;
    string currentFunctionName = "";
    vector<DataType> currentParamTypes;
%}

%union {
    int integer_value;
    float double_value;
    std::string* string_value;
    
    ASTNode* ast_node;
    ExpressionNode* expr_node;
    StatementNode* stmt_node;
    ProcedureNode* proc_node;
    
    DataType data_type;
}

%token INTEGER
%token BOOL
%token <string_value> NAME
%token ASSIGN_OP
%token FLOAT
%token <integer_value> INT_NUM
%token <double_value> FLOAT_NUM
%token VOID
%token WRITE
%token SEMICOLON
%token COLON
%token COMMA
%token READ
%token STRING
%token <string_value> STR_CONST

%token PLUS
%token MINUS
%token LEFT_CURLY_BRACKET
%token RIGHT_CURLY_BRACKET
%token LEFT_ROUND_BRACKET
%token RIGHT_ROUND_BRACKET
%token MULT
%token DIV
%token LT
%token LE
%token GT
%token GE
%token NE
%token EQ
%token AND
%token OR
%token NOT
%token QM

// L4: control flow keywords
%token IF
%token ELSE
%token WHILE
%token DO

// Operator precedence (low → high)
%nonassoc IFX          // dummy token: lower precedence than ELSE
%nonassoc ELSE         // shift ELSE before reducing bare IF rule
%right QM COLON
%left OR
%left AND
%left EQ NE LT LE GT GE
%left PLUS MINUS
%left MULT DIV
%right NOT UMINUS

%type <data_type> return_type
%type <expr_node> expression rel_expression constant variable
%type <stmt_node> statement statement_list optional_statement_list
%type <stmt_node> if_statement while_statement do_while_statement
%type <stmt_node> assignment_statement read_statement write_statement

%start program

%%

program:
    variable_declaration_list procedure
|   variable_declaration_list func_dec procedure
|   variable_declaration_list func_dec variable_declaration_list procedure
|   func_dec procedure
|   func_dec variable_declaration_list procedure
|   procedure
;

func_dec:
    function_header LEFT_ROUND_BRACKET arg_list RIGHT_ROUND_BRACKET SEMICOLON
    {
        if(!globalSymbolTable->declareProcedure(currentFunctionName, currentReturnType, currentParamTypes, yylineno)) {
            
            semantic_error_flag = true;
        }
        currentParamTypes.clear();
        globalSymbolTable->exitScope();
    }
;

procedure:
    function_header LEFT_ROUND_BRACKET arg_list RIGHT_ROUND_BRACKET LEFT_CURLY_BRACKET optional_variable_declaration_list optional_statement_list RIGHT_CURLY_BRACKET
    {
        if(!globalSymbolTable->declareProcedure(currentFunctionName, currentReturnType, currentParamTypes, yylineno)) {
            semantic_error_flag = true;
        }
        if (currentProcedure) {
            currentProcedure->setBody($7);
            programRoot->addProcedure(currentProcedure);
            currentProcedure = nullptr;
        }
        currentParamTypes.clear();
        globalSymbolTable->exitScope();
    }
;


return_type:
    VOID        { $$ = TYPE_VOID;   }
|   INTEGER     { $$ = TYPE_INT;    }
|   FLOAT       { $$ = TYPE_FLOAT;  }
|   BOOL        { $$ = TYPE_BOOL;   }
|   STRING      { $$ = TYPE_STRING; }
;

function_header:
    return_type NAME
    {
        currentReturnType = $1;
        currentFunctionName = *$2;
        currentProcedure = new ProcedureNode(currentFunctionName, currentReturnType);
        currentParamTypes.clear();
        globalSymbolTable->enterScope();
    }
;

arg_list:
    /* empty */
|   non_empty_arg_list
;

non_empty_arg_list:
    return_type NAME
    {
        if (currentProcedure) {
            currentProcedure->addParameter($1, *$2);
            globalSymbolTable->declareSymbol(*$2, $1, true, yylineno);
            currentParamTypes.push_back($1);
        }
    }
|   non_empty_arg_list COMMA return_type NAME
    {
        if (currentProcedure) {
            currentProcedure->addParameter($3, *$4);
            globalSymbolTable->declareSymbol(*$4, $3, true, yylineno);
            currentParamTypes.push_back($3);
        }
    }
;

optional_variable_declaration_list:
    /* empty */
|   variable_declaration_list
;

variable_declaration_list:
    variable_declaration
|   variable_declaration_list variable_declaration
;

variable_declaration:
    return_type_and_vars SEMICOLON
;

return_type_and_vars:
    return_type NAME
    {
        currentVariableType = $1;

        if (*$2 == currentFunctionName) {
            cerr << "Error at line " << yylineno
                 << ": variable name '" << *$2
                 << "' conflicts with enclosing procedure name" << endl;
            semantic_error_flag = true;
        }
        if (!globalSymbolTable->declareSymbol(*$2, currentVariableType, false, yylineno)) {
            semantic_error_flag = true;
        }
        if (currentProcedure) {
            currentProcedure->addLocalVariable(currentVariableType, *$2);
        }
        else if (programRoot) {
            programRoot->addGlobalVariable(currentVariableType, *$2);
        }
    }
|   return_type_and_vars COMMA NAME
    {
        if (*$3 == currentFunctionName) {
            cerr << "Error at line " << yylineno
                 << ": variable name '" << *$3
                 << "' conflicts with enclosing procedure name" << endl;
            semantic_error_flag = true;
        }
        if (!globalSymbolTable->declareSymbol(*$3, currentVariableType, false, yylineno)) {
            semantic_error_flag = true;
        }
        if (currentProcedure) {
            currentProcedure->addLocalVariable(currentVariableType, *$3);
        }
        else if (programRoot) {
            programRoot->addGlobalVariable(currentVariableType, *$3);
        }
    }
;

// ─── Statement grammar (L4) ───────────────────────────────────────────────────

optional_statement_list:
    /* empty */
    {
        $$ = new SequenceNode();
    }
|   statement_list
    {
        $$ = $1;
    }
;

// Left-recursive list of statements — Bison handles left recursion efficiently
statement_list:
    statement
    {
        $$ = $1;
    }
|   statement_list statement
    {
        SequenceNode* seq1 = (SequenceNode*)$1;
        SequenceNode* seq2 = (SequenceNode*)$2;
        for (auto stmt : seq2->statements) {
            seq1->addStatement(stmt);
        }
        $$ = seq1;
    }
;

// Single statement — every alternative wraps its node into a SequenceNode
// so statement_list can always merge uniformly.
statement:
    assignment_statement
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement($1);
        $$ = seq;
    }
|   read_statement
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement($1);
        $$ = seq;
    }
|   write_statement
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement($1);
        $$ = seq;
    }
|   if_statement      { $$ = $1; }
|   while_statement   { $$ = $1; }
|   do_while_statement{ $$ = $1; }
|   LEFT_CURLY_BRACKET optional_statement_list RIGHT_CURLY_BRACKET
    {
        $$ = $2;
    }
;

// ─── L4: Control-flow statements ─────────────────────────────────────────────

// %prec IFX resolves dangling-else: ELSE binds to nearest IF (shift wins)
if_statement:
    IF LEFT_ROUND_BRACKET expression RIGHT_ROUND_BRACKET statement %prec IFX
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement(new IfNode($3, $5));
        $$ = seq;
    }
|   IF LEFT_ROUND_BRACKET expression RIGHT_ROUND_BRACKET statement ELSE statement
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement(new IfElseNode($3, $5, $7));
        $$ = seq;
    }
;

while_statement:
    WHILE LEFT_ROUND_BRACKET expression RIGHT_ROUND_BRACKET statement
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement(new WhileNode($3, $5));
        $$ = seq;
    }
;

do_while_statement:
    DO statement WHILE LEFT_ROUND_BRACKET expression RIGHT_ROUND_BRACKET SEMICOLON
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement(new DoWhileNode($2, $5));
        $$ = seq;
    }
;

// ─── Existing statement types ────────────────────────────────────────────────

read_statement:
    READ variable SEMICOLON
    {
        NameNode* var = (NameNode*)$2;
        $$ = new ReadNode(var->name, var->dataType);
    }
;

write_statement:
    WRITE expression SEMICOLON
    {
        $$ = new WriteNode($2);
    }
;

assignment_statement:
    variable ASSIGN_OP expression SEMICOLON
    {
        NameNode* var = (NameNode*)$1;
        $$ = new AssignmentNode(var->name, $3, var->dataType);
    }
;

expression:
    variable
    { $$ = $1; }
|   MINUS expression %prec UMINUS
    { $$ = new UnaryMinusNode($2); }
|   constant
    { $$ = $1; }
|   LEFT_ROUND_BRACKET expression RIGHT_ROUND_BRACKET
    { $$ = $2; }
|   expression PLUS expression
    { $$ = new ArithOpNode("Plus",  $1, $3); }
|   expression MINUS expression
    { $$ = new ArithOpNode("Minus", $1, $3); }
|   expression MULT expression
    { $$ = new ArithOpNode("Mult",  $1, $3); }
|   expression DIV expression
    { $$ = new ArithOpNode("Div",   $1, $3); }
|   expression AND expression
    { $$ = new LogicalOpNode("AND", $1, $3); }
|   expression OR expression
    { $$ = new LogicalOpNode("OR",  $1, $3); }
|   NOT expression %prec NOT
    { $$ = new NotNode($2); }
|   rel_expression
    { $$ = $1; }
|   expression QM expression COLON expression
    { $$ = new TernaryNode($1, $3, $5); }
;

rel_expression:
    expression LT expression { $$ = new RelOpNode("LT", $1, $3); }
|   expression LE expression { $$ = new RelOpNode("LE", $1, $3); }
|   expression GT expression { $$ = new RelOpNode("GT", $1, $3); }
|   expression GE expression { $$ = new RelOpNode("GE", $1, $3); }
|   expression NE expression { $$ = new RelOpNode("NE", $1, $3); }
|   expression EQ expression { $$ = new RelOpNode("EQ", $1, $3); }
;

variable:
    NAME
    {
        DataType varType = globalSymbolTable->getSymbolType(*$1);
        $$ = new NameNode(*$1, varType);
    }
;

constant:
    INT_NUM   { $$ = new NumberNode($1); }
|   FLOAT_NUM { $$ = new FloatNode($1);  }
|   STR_CONST { $$ = new StringNode(*$1); }
;

%%
void yyerror(string msg) {
    cerr << "Error at line " << yylineno << ": " << msg << endl;
    semantic_error_flag = true;
}
