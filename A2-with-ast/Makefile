CPP = g++
BISON = bison
LEX = lex
Cflags = -g -std=c++11

sclp: lex.yy.o parser.tab.o main.o ast.o symbolTable.o
	$(CPP) $(Cflags) -o sclp lex.yy.o parser.tab.o main.o ast.o symbolTable.o -ll
lex.yy.o: lex.yy.c parser.tab.h
	$(CPP) $(Cflags) -c lex.yy.c
lex.yy.c: scanner1.l parser.tab.h
	$(LEX) scanner1.l
parser.tab.o: parser.tab.c parser.tab.h ast.h symbolTable.h
	$(CPP) $(Cflags) -c parser.tab.c
parser.tab.c parser.tab.h: parser.y
	$(BISON) -d -t -v parser.y
main.o: main.cpp parser.tab.h
	$(CPP) $(Cflags) -c main.cpp
ast.o: ast.cc ast.h
	$(CPP) $(Cflags) -c ast.cc
symbolTable.o: symbolTable.cc symbolTable.h
	$(CPP) $(Cflags) -c symbolTable.cc

clean:
	rm -f *.o scanner1.c parser.tab.c parser.tab.* parser.output sclp *.toks lex.yy.* *.log