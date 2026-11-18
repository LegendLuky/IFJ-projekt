CC = gcc
CFLAGS = -Wall -Wextra -Werror -pedantic -std=c11 -Isrc

TARGET = ifj26
SRCS = src/main.c src/parser.c src/expression_parser.c src/lexer.c src/ast.c src/indent_stack.c  src/symtable.c src/temp_hash.c src/token_queue.c src/semantics.c src/codegen.c
OBJS = $(SRCS:.c=.o)

TEST_TARGET = test_parser
TEST_SRCS = src/parser.c tests/test_parser.c src/expression_parser.c src/ast.c

.PHONY: all build clean format

all: build

build: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

format:
	clang-format -i --style=file src/*.c src/*.h

clean:
	rm -f $(OBJS) $(TARGET) test_parser.exe

test: $(TEST_SRCS)
	$(CC) $(CFLAGS) $^ -o $(TEST_TARGET)
	./$(TEST_TARGET)
