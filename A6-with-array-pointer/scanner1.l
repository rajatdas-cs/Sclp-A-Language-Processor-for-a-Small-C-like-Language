%{
    #include <string>
    #include <iostream>

    using namespace std;

    #include "ast.h"
    #include "parser.tab.h"

    extern "C" void store_token_name(const char* token_name,const char* lexeme, int lineno);
    extern "C" void error_handling();
%}

%option yylineno
%option noyywrap

digit [0-9]
letter [a-zA-Z_]
whitespace [ \t\n\r]
operator [-+*/]
delimiter [,;?:{}()]
%%
{whitespace} {};

";" {store_token_name("SEMICOLON", yytext, yylineno);return SEMICOLON;}
"," {store_token_name("COMMA", yytext, yylineno); return COMMA;}
"read" {store_token_name("READ", yytext, yylineno);return READ;}
"float" {store_token_name("FLOAT", yytext, yylineno);return FLOAT;}
"int" {store_token_name("INTEGER", yytext, yylineno);return INTEGER;}
"string" {store_token_name("STRING", yytext, yylineno);return STRING;}
"bool" {store_token_name("BOOL", yytext, yylineno);return BOOL;}
"void" {store_token_name("VOID", yytext, yylineno);return VOID;}
"print" {store_token_name("WRITE", yytext, yylineno);return WRITE;}

"if"    {store_token_name("IF",    yytext, yylineno); return IF;}
"else"  {store_token_name("ELSE",  yytext, yylineno); return ELSE;}
"while" {store_token_name("WHILE", yytext, yylineno); return WHILE;}
"do"    {store_token_name("DO",    yytext, yylineno); return DO;}
"return" {store_token_name("RETURN", yytext, yylineno); return RETURN;}

"+" {store_token_name("PLUS", yytext, yylineno);return PLUS;}
"-" {store_token_name("MINUS", yytext, yylineno);return MINUS;}
"*" {store_token_name("MULT", yytext, yylineno);return MULT;}
"/" {store_token_name("DIV", yytext, yylineno);return DIV;}
"{" {store_token_name("LEFT_CURLY_BRACKET", yytext, yylineno);return LEFT_CURLY_BRACKET;}
"}" {store_token_name("RIGHT_CURLY_BRACKET", yytext, yylineno);return RIGHT_CURLY_BRACKET;}
"(" {store_token_name("LEFT_ROUND_BRACKET", yytext, yylineno);return LEFT_ROUND_BRACKET;}
")" {store_token_name("RIGHT_ROUND_BRACKET", yytext, yylineno);return RIGHT_ROUND_BRACKET;}
\"[^"\n]*\"  {store_token_name("STR_CONST", yytext, yylineno);yylval.string_value = new std::string(yytext); return STR_CONST;}

"<"  {store_token_name("LESS_THAN",          yytext, yylineno);return LT;}
"<=" {store_token_name("LESS_THAN_EQUAL",    yytext, yylineno);return LE;}
">"  {store_token_name("GREATER_THAN",       yytext, yylineno);return GT;}
">=" {store_token_name("GREATER_THAN_EQUAL", yytext, yylineno);return GE;}
"!=" {store_token_name("NOT_EQUAL",          yytext, yylineno);return NE;}
"==" {store_token_name("EQUAL",              yytext, yylineno);return EQ;}
"&&" {store_token_name("AND",                yytext, yylineno);return AND;}
"||" {store_token_name("OR",                 yytext, yylineno);return OR;}
"!"  {store_token_name("NOT",                yytext, yylineno);return NOT;}

"?" {store_token_name("QUESTION_MARK", yytext, yylineno);return QM;}
":" {store_token_name("COLON",         yytext, yylineno);return COLON;}
"[" {store_token_name("LEFT_SQUARE_BRACKET",  yytext, yylineno); return LEFT_SQ;}
"]" {store_token_name("RIGHT_SQUARE_BRACKET", yytext, yylineno); return RIGHT_SQ;}
"&" {store_token_name("AMPERSAND", yytext, yylineno); return AMPERSAND;}

"=" {store_token_name("ASSIGN_OP", yytext, yylineno); return ASSIGN_OP;}

{letter}({letter}|{digit})* {store_token_name("NAME", yytext, yylineno);yylval.string_value = new std::string(yytext); return NAME;}
{digit}+\.{digit}* {store_token_name("FLOAT_NUM", yytext, yylineno);yylval.double_value = atof(yytext); return FLOAT_NUM;}
{digit}+ {store_token_name("INT_NUM", yytext, yylineno);yylval.integer_value = atoi(yytext); return INT_NUM;}

"//".*  {}
. {error_handling();}

%%
