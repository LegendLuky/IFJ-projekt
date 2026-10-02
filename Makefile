CC = gcc
CFLAGS = -Wall -Wextra -Werror -pedantic -std=c11

TARGET = ifj26
SRCS = main.c parser.c
OBJS = $(SRCS:.c=.o)

.PHONY: all build clean format

all: build

build: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

format:
	clang-format -i --style=file *.c *.h

clean:
	rm -f $(OBJS) $(TARGET)
