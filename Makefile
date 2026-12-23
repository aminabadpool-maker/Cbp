CC = gcc
CFLAGS = -std=c11 -O2 -Isrc -Wall -Wextra -Werror
LIBS = -lcurl
TARGET = cbp
SRCS = main.c src/http_curl.c

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LIBS)

asan: $(SRCS)
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined $(SRCS) -o $(TARGET)_asan $(LIBS)

clean:
	rm -f $(TARGET) $(TARGET)_asan
