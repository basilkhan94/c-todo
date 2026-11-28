CC      ?= gcc
CFLAGS  ?= -std=c99 -Wall -Wextra -O2
CPPFLAGS += -Isrc

.PHONY: all test clean

all: todo test_todo

todo: src/todo.c src/main.c src/todo.h
	$(CC) $(CFLAGS) $(CPPFLAGS) src/todo.c src/main.c -o $@

test_todo: src/todo.c tests/test_todo.c src/todo.h
	$(CC) $(CFLAGS) $(CPPFLAGS) src/todo.c tests/test_todo.c -o $@

test: test_todo
	./test_todo

clean:
	rm -f todo test_todo *.tsv
	del /q todo.exe test_todo.exe 2>NUL
