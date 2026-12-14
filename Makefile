CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2

all: bin/citu_lexer bin/citu_parser bin/citu_semantic bin/citu_codegen bin/citu_optimizer bin/citu_optimizer2

bin/citu_lexer: src/lexer.c src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/lexer.c src/token.c

bin/citu_parser: src/parser.c src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/parser.c src/token.c

bin/citu_semantic: src/semantic.c src/ast.c src/ast.h src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/semantic.c src/ast.c src/token.c

bin/citu_codegen: src/codegen.c src/ast.c src/ast.h src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/codegen.c src/ast.c src/token.c

bin/citu_optimizer: src/optimizer.c src/tac.c src/tac.h src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/optimizer.c src/tac.c src/token.c

bin/citu_optimizer2: src/optimizer2.c src/tac.c src/tac.h src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/optimizer2.c src/tac.c src/token.c

test: all
	sh tests/run_tests.sh

clean:
	rm -rf bin
	rm -f examples/*.tok examples/*.ast examples/*.sym examples/*.sem examples/*.err examples/*.tac examples/*.opt examples/*.opt2

.PHONY: all test clean
