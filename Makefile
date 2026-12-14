CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -pedantic -O2

all: bin/citu_lexer bin/citu_parser

bin/citu_lexer: src/lexer.c src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/lexer.c src/token.c

bin/citu_parser: src/parser.c src/token.c src/token.h
	mkdir -p bin
	$(CC) $(CFLAGS) -o $@ src/parser.c src/token.c

test: all
	sh tests/run_tests.sh

clean:
	rm -rf bin
	rm -f examples/*.tok examples/*.ast examples/*.sym

.PHONY: all test clean
