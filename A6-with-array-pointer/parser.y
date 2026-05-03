%{
    #include "ast.h"
    #include "symbolTable.h"
    #include <iostream>
    #include <string>
    #include <vector>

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
    DataType currentPtrBaseType = TYPE_INT;  // L6: base type for pointer decls

    static void resetFunctionContext() {
        currentProcedure = nullptr;
        currentReturnType = TYPE_VOID;
        currentVariableType = TYPE_VOID;
        currentFunctionName.clear();
        currentParamTypes.clear();
    }

    static void finishFunction(bool isDefinition, StatementNode* body) {
        bool ok = isDefinition
            ? globalSymbolTable->defineProcedure(currentFunctionName, currentReturnType, currentParamTypes, yylineno)
            : globalSymbolTable->declareProcedure(currentFunctionName, currentReturnType, currentParamTypes, yylineno);

        if (!ok) semantic_error_flag = true;

        if (isDefinition && currentProcedure) {
            currentProcedure->setBody(body);
            programRoot->addProcedure(currentProcedure);
        } else {
            delete currentProcedure;
        }

        globalSymbolTable->exitScope();
        resetFunctionContext();
    }
%}

%union {
    int integer_value;
    float double_value;
    std::string* string_value;

    ASTNode* ast_node;
    ExpressionNode* expr_node;
    StatementNode* stmt_node;
    ProcedureNode* proc_node;
    std::vector<ExpressionNode*>* expr_list;
    std::vector<int>* int_list;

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
%token RETURN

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
%token IF
%token ELSE
%token WHILE
%token DO

%token LEFT_SQ
%token RIGHT_SQ
%token AMPERSAND

%type <int_list>  dim_list
%type <expr_list> index_list actual_argument_list non_empty_actual_argument_list
%nonassoc IFX
%nonassoc ELSE
%right QM COLON
%left OR
%left AND
%left EQ NE LT LE GT GE
%left PLUS MINUS
%left MULT DIV
%right NOT UMINUS DEREF ADDROF

%type <data_type> return_type pointer_base_type
%type <expr_node> expression rel_expression constant variable function_call
%type <stmt_node> statement statement_list optional_statement_list
%type <stmt_node> if_statement while_statement do_while_statement
%type <stmt_node> assignment_statement read_statement write_statement
%type <stmt_node> return_statement call_statement compound_statement

%start program

%%

program:
    external_list
;

external_list:
    /* empty */
|   external_list external
;

external:
    variable_declaration
|   function_declaration
|   function_definition
;

function_declaration:
    function_header LEFT_ROUND_BRACKET arg_list RIGHT_ROUND_BRACKET SEMICOLON
    {
        finishFunction(false, nullptr);
    }
;

function_definition:
    function_header LEFT_ROUND_BRACKET arg_list RIGHT_ROUND_BRACKET compound_statement
    {
        finishFunction(true, $5);
    }
;

function_header:
    return_type NAME
    {
        currentReturnType = $1;
        currentFunctionName = *$2;
        currentProcedure = new ProcedureNode(currentFunctionName, currentReturnType);
        currentParamTypes.clear();
        globalSymbolTable->enterScope();
        delete $2;
    }
;

arg_list:
    /* empty */
|   non_empty_arg_list
;

non_empty_arg_list:
    return_type NAME
    {
        currentProcedure->addParameter($1, *$2);
        if (!globalSymbolTable->declareSymbol(*$2, $1, true, yylineno)) {
            semantic_error_flag = true;
        }
        currentParamTypes.push_back($1);
        delete $2;
    }
|   non_empty_arg_list COMMA return_type NAME
    {
        currentProcedure->addParameter($3, *$4);
        if (!globalSymbolTable->declareSymbol(*$4, $3, true, yylineno)) {
            semantic_error_flag = true;
        }
        currentParamTypes.push_back($3);
        delete $4;
    }
;

compound_statement:
    LEFT_CURLY_BRACKET optional_variable_declaration_list optional_statement_list RIGHT_CURLY_BRACKET
    {
        $$ = $3;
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
|   /* L6: int a[4][5]; — N-D array */
    return_type NAME dim_list SEMICOLON
    {
        string nm = *$2; delete $2;
        vector<int>& d = *$3;
        if (!globalSymbolTable->declareArray(nm, $1, d, yylineno))
            semantic_error_flag = true;
        if (currentProcedure)
            currentProcedure->addLocalArray($1, nm, d);
        else
            programRoot->addGlobalArray($1, nm, d);
        delete $3;
    }
|   /* L6: int* p; */
    pointer_base_type NAME SEMICOLON
    {
        string nm = *$2; delete $2;
        if (!globalSymbolTable->declarePointer(nm, $1, yylineno))
            semantic_error_flag = true;
        if (currentProcedure)
            currentProcedure->addLocalVariable(TYPE_INT, nm);
        else
            programRoot->addGlobalVariable(TYPE_INT, nm);
    }
;

/* one or more [N] dimension sizes */
dim_list:
    LEFT_SQ INT_NUM RIGHT_SQ
    {
        $$ = new vector<int>();
        $$->push_back($2);
    }
|   dim_list LEFT_SQ INT_NUM RIGHT_SQ
    {
        $1->push_back($3);
        $$ = $1;
    }
;

/* one or more [expr] index expressions */
index_list:
    LEFT_SQ expression RIGHT_SQ
    {
        $$ = new vector<ExpressionNode*>();
        $$->push_back($2);
    }
|   index_list LEFT_SQ expression RIGHT_SQ
    {
        $1->push_back($3);
        $$ = $1;
    }
;

return_type_and_vars:
    return_type NAME
    {
        currentVariableType = $1;

        if (*$2 == currentFunctionName) {
            semantic_error_flag = true;
        }
        if (!globalSymbolTable->declareSymbol(*$2, currentVariableType, false, yylineno)) {
            semantic_error_flag = true;
        }
        if (currentProcedure) {
            currentProcedure->addLocalVariable(currentVariableType, *$2);
        } else {
            programRoot->addGlobalVariable(currentVariableType, *$2);
        }
        delete $2;
    }
|   return_type_and_vars COMMA NAME
    {
        if (*$3 == currentFunctionName) {
            semantic_error_flag = true;
        }
        if (!globalSymbolTable->declareSymbol(*$3, currentVariableType, false, yylineno)) {
            semantic_error_flag = true;
        }
        if (currentProcedure) {
            currentProcedure->addLocalVariable(currentVariableType, *$3);
        } else {
            programRoot->addGlobalVariable(currentVariableType, *$3);
        }
        delete $3;
    }
;

return_type:
    VOID        { $$ = TYPE_VOID;   }
|   INTEGER     { $$ = TYPE_INT;    }
|   FLOAT       { $$ = TYPE_FLOAT;  }
|   BOOL        { $$ = TYPE_BOOL;   }
|   STRING      { $$ = TYPE_STRING; }
;

/* L6: base type for a pointer declaration  (int*, float*, etc.) */
pointer_base_type:
    INTEGER MULT  { $$ = TYPE_INT;   }
|   FLOAT   MULT  { $$ = TYPE_FLOAT; }
|   BOOL    MULT  { $$ = TYPE_BOOL;  }
|   STRING  MULT  { $$ = TYPE_STRING; }
;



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
|   return_statement
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement($1);
        $$ = seq;
    }
|   call_statement
    {
        SequenceNode* seq = new SequenceNode();
        seq->addStatement($1);
        $$ = seq;
    }
|   if_statement       { $$ = $1; }
|   while_statement    { $$ = $1; }
|   do_while_statement { $$ = $1; }
|   compound_statement
    {
        $$ = $1;
    }
;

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

read_statement:
    READ variable SEMICOLON
    {
        NameNode* var = (NameNode*)$2;
        $$ = new ReadNode(var->name, var->dataType);
    }
|   READ NAME index_list SEMICOLON
    {
        Symbol* sym = globalSymbolTable->lookupSymbol(*$2);
        DataType et = (sym && sym->isArray) ? sym->elemType : TYPE_INT;
        vector<int> d = (sym && sym->isArray) ? sym->dims : vector<int>();
        $$ = new ReadArrayNode(*$2, *$3, et, d);
        delete $2; delete $3;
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
|   /* L6: a[i][j]... = expr */
    NAME index_list ASSIGN_OP expression SEMICOLON
    {
        Symbol* sym = globalSymbolTable->lookupSymbol(*$1);
        DataType et = (sym && sym->isArray) ? sym->elemType : TYPE_INT;
        vector<int> d = (sym && sym->isArray) ? sym->dims : vector<int>();
        $$ = new ArrayAssignNode(*$1, *$2, $4, et, d);
        delete $1; delete $2;
    }
|   /* L6: *p = expr */
    MULT expression ASSIGN_OP expression SEMICOLON
    {
        Symbol* sym = nullptr;
        if ($2->nodeType == NODE_NAME) {
            NameNode* n = (NameNode*)$2;
            sym = globalSymbolTable->lookupSymbol(n->name);
        }
        DataType et = (sym && sym->isPointer) ? sym->elemType : TYPE_INT;
        $$ = new DerefAssignNode($2, $4, et);
    }
;

call_statement:
    function_call SEMICOLON
    {
        $$ = new CallStatementNode((FunctionCallNode*)$1);
    }
;

return_statement:
    RETURN SEMICOLON
    {
        $$ = new ReturnNode();
    }
|   RETURN expression SEMICOLON
    {
        $$ = new ReturnNode($2);
    }
;

expression:
    variable
    { $$ = $1; }
|   function_call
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
    /* L6: array element read */
|   NAME index_list
    {
        Symbol* sym = globalSymbolTable->lookupSymbol(*$1);
        DataType et = (sym && sym->isArray) ? sym->elemType : TYPE_INT;
        vector<int> d = (sym && sym->isArray) ? sym->dims : vector<int>();
        $$ = new ArrayAccessNode(*$1, *$2, et, d);
        delete $1; delete $2;
    }
    /* L6: address-of */
|   AMPERSAND NAME %prec ADDROF
    {
        $$ = new AddrOfNode(*$2);
        delete $2;
    }
    /* L6: dereference */
|   MULT expression %prec DEREF
    {
        Symbol* sym = nullptr;
        if ($2->nodeType == NODE_NAME)
            sym = globalSymbolTable->lookupSymbol(((NameNode*)$2)->name);
        DataType et = (sym && sym->isPointer) ? sym->elemType : TYPE_INT;
        $$ = new DerefNode($2, et);
    }
;

rel_expression:
    expression LT expression { $$ = new RelOpNode("LT", $1, $3); }
|   expression LE expression { $$ = new RelOpNode("LE", $1, $3); }
|   expression GT expression { $$ = new RelOpNode("GT", $1, $3); }
|   expression GE expression { $$ = new RelOpNode("GE", $1, $3); }
|   expression NE expression { $$ = new RelOpNode("NE", $1, $3); }
|   expression EQ expression { $$ = new RelOpNode("EQ", $1, $3); }
;

function_call:
    NAME LEFT_ROUND_BRACKET actual_argument_list RIGHT_ROUND_BRACKET
    {
        $$ = new FunctionCallNode(*$1, *$3);
        delete $1;
        delete $3;
    }
;

actual_argument_list:
    /* empty */
    {
        $$ = new vector<ExpressionNode*>();
    }
|   non_empty_actual_argument_list
    {
        $$ = $1;
    }
;

non_empty_actual_argument_list:
    expression
    {
        $$ = new vector<ExpressionNode*>();
        $$->push_back($1);
    }
|   non_empty_actual_argument_list COMMA expression
    {
        $1->push_back($3);
        $$ = $1;
    }
;

variable:
    NAME
    {
        DataType varType = globalSymbolTable->getSymbolType(*$1);
        $$ = new NameNode(*$1, varType);
        delete $1;
    }
;

constant:
    INT_NUM   { $$ = new NumberNode($1); }
|   FLOAT_NUM { $$ = new FloatNode($1);  }
|   STR_CONST { $$ = new StringNode(*$1); delete $1; }
;

%%

void yyerror(string msg) {
    cerr << "Error at line " << yylineno << ": " << msg << endl;
    semantic_error_flag = true;
}
