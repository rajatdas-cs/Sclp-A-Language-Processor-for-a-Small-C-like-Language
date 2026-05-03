#include "ast.h"
#include "symbolTable.h"
#include <iostream>
#include <string>
#include <fstream>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "store_tokens.hh"
#include "error_handling.hh"

using namespace std;

extern FILE *yyin;
extern int yyparse();
extern int yylex();
extern char* yytext;
extern ProgramNode* programRoot;

bool show_tokens_flag = false;
bool sa_scan_flag = false;
bool illegal_char_flag = false;
bool sa_parse_flag = false;
bool show_ast_flag = false;
bool semantic_error_flag = false;

FILE *tokens_file = NULL;
string global_toks_file;
string global_ast_file;

void process_command_options(int argc, char * argv[]){
    string filename = "";

    for(int i = 1; i < argc; i++){
        if (strcmp(argv[i], "--show-tokens") == 0){
            show_tokens_flag = true;
        }
        else if(strcmp(argv[i], "--sa-scan") == 0){
            sa_scan_flag = true;
        }
        else if(strcmp(argv[i], "--show-ast") == 0){
            show_ast_flag = true;
        }
        else if(strcmp(argv[i], "--sa-parse") == 0){
            sa_parse_flag = true;
        }
        else {
            filename = argv[i];
        }
    }

    // cout<<filename<<endl;

    if (filename == ""){
        cerr << "Usage: sclp [--show-tokens] <filename>" << endl;
        exit(1);
    }

    yyin = fopen(filename.c_str(), "r");

    if (show_tokens_flag){
        string toks_filename = filename + ".toks";
        global_toks_file = toks_filename;
        tokens_file = fopen(toks_filename.c_str(), "w");

        if (!tokens_file){
            cerr << "Error: Cannot create tokens file" << toks_filename << endl;
            exit(1);
        }
    }

    if (show_ast_flag){
        string ast_filename = filename + ".ast";
        global_ast_file = ast_filename;
    }
}

extern "C" void error_handling() {
    illegal_char_flag = true;
    cerr<<"Illegal Character\n";
    exit(1);
}

extern "C" void store_token_name(const char* token_name, const char* lexeme, int lineno){
    if (show_tokens_flag && tokens_file){
        fprintf(tokens_file, "\tToken Name: %s \tLexeme: %s \t Lineno: %d\n",
                token_name, lexeme, lineno);
    }
}

int main(int argc, char * argv[]){
    process_command_options(argc, argv);

    if(sa_scan_flag) {
        int token;

        while((token=yylex())!=0) {
            // cout<<token<<" "<<yytext<<"\n";
        }
    }
    else if(sa_parse_flag){
        int status = yyparse();
        if(status==0) {
            exit(0);
        }

        cerr<<"err\n";
        exit(1);

        // int token;
        // token=yyparse();
        // if(token==0)
    }
    else {
        ofstream ast_file(global_ast_file);

        int status = yyparse();
        if(status!=0) {
            cerr<<"err\n";
            exit(1);
        }

        // cout << "entered here" << endl;
        bool typecheck_passed = programRoot->typeCheck();
        // cout<<"sem : "<<semantic_error_flag<<endl;

        if(typecheck_passed == false || semantic_error_flag) {
            cerr<<"err\n";
            exit(1);
        }

        if(typecheck_passed && show_ast_flag) {

            streambuf* old_cout = cout.rdbuf();
            cout.rdbuf(ast_file.rdbuf());

            programRoot->print();

            cout.rdbuf(old_cout);

            if (tokens_file){
                fclose(tokens_file);
                tokens_file = NULL;
            }

            ast_file.close();
        }
        else {

            ast_file.close();
            // cout<<status<<"\n";

            if(status!=0 || illegal_char_flag) {
                //cout<<global_toks_file.c_str()<<endl;
                FILE *wp = fopen(global_toks_file.c_str(), "w");

                if(wp) {
                    // cout<<"her\n";
                    fclose(wp);
                }
            }

            return status;
        }
    }

    return 0;
}