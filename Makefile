CC = gcc
CFLAGS = -Wall -Wextra -Werror -pedantic -std=c11

TARGET = ifj26
SRCS = src/main.c src/parser.c src/codegen.c
OBJS = $(SRCS:.c=.o)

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
	rm -f $(OBJS) $(TARGET)
