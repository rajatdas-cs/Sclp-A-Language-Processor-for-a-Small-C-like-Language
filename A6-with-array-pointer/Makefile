CPP    = g++
BISON  = bison
LEX    = lex
CFLAGS = -g -std=c++11

OBJS = lex.yy.o parser.tab.o main.o ast.o symbolTable.o tac.o rtl.o asm.o

sclp: $(OBJS)
	$(CPP) $(CFLAGS) -o sclp $(OBJS)

lex.yy.o: lex.yy.c parser.tab.h
	$(CPP) $(CFLAGS) -c lex.yy.c

lex.yy.c: scanner1.l parser.tab.h
	$(LEX) scanner1.l

parser.tab.o: parser.tab.c parser.tab.h ast.h symbolTable.h
	$(CPP) $(CFLAGS) -c parser.tab.c

parser.tab.c parser.tab.h: parser.y
	$(BISON) -d -t -v parser.y

main.o: main.cpp ast.h symbolTable.h tac.h rtl.h asm.h
	$(CPP) $(CFLAGS) -c main.cpp

ast.o: ast.cc ast.h tac.h
	$(CPP) $(CFLAGS) -c ast.cc

symbolTable.o: symbolTable.cc symbolTable.h ast.h
	$(CPP) $(CFLAGS) -c symbolTable.cc

tac.o: tac.cc tac.h ast.h
	$(CPP) $(CFLAGS) -c tac.cc

rtl.o: rtl.cc rtl.h tac.h symbolTable.h
	$(CPP) $(CFLAGS) -c rtl.cc

asm.o: asm.cc asm.h ast.h rtl.h
	$(CPP) $(CFLAGS) -c asm.cc

clean:
	rm -f *.o lex.yy.c parser.tab.c parser.tab.h parser.output sclp \
	      *.toks *.ast *.tac *.rtl *.spim *.log
